#include "merge.h"
#include "../refs/refs.h"
#include "../objects/commit.h"
#include "../objects/tree.h"
#include "../objects/blob.h"
#include "checkout.h"
#include "../refs/reflog.h"
#include "../../storage/disk.h"
#include "../../util/diff.h"
#include <iostream>
#include <queue>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

namespace mygit {
namespace core {

bool is_ancestor(const std::string& ancestor, const std::string& descendant) {
    if (ancestor == descendant) return true;

    std::queue<std::string> q;
    std::unordered_set<std::string> visited;

    q.push(descendant);
    while (!q.empty()) {
        std::string current = q.front();
        q.pop();

        if (current == ancestor) return true;
        if (visited.count(current)) continue;
        visited.insert(current);

        try {
            std::vector<char> raw = storage::read_object(current);
            auto null_pos = std::find(raw.begin(), raw.end(), '\0');
            if (null_pos == raw.end()) continue;

            std::string type(raw.begin(), std::find(raw.begin(), null_pos, ' '));
            if (type == "commit") {
                std::vector<char> payload(null_pos + 1, raw.end());
                Commit c = parse_commit(payload);
                for (const auto& p : c.parent_hashes) q.push(p);
            }
        } catch (...) {}
    }
    return false;
}

std::string find_merge_base(const std::string& sha1, const std::string& sha2) {
    std::unordered_set<std::string> ancestors1;
    std::queue<std::string> q;

    q.push(sha1);
    while (!q.empty()) {
        std::string current = q.front();
        q.pop();
        if (ancestors1.count(current)) continue;
        ancestors1.insert(current);

        try {
            std::vector<char> raw = storage::read_object(current);
            auto null_pos = std::find(raw.begin(), raw.end(), '\0');
            if (null_pos == raw.end()) continue;
            std::vector<char> payload(null_pos + 1, raw.end());
            Commit c = parse_commit(payload);
            for (const auto& p : c.parent_hashes) q.push(p);
        } catch (...) {}
    }

    q.push(sha2);
    std::unordered_set<std::string> visited2;
    while (!q.empty()) {
        std::string current = q.front();
        q.pop();
        if (visited2.count(current)) continue;
        visited2.insert(current);

        if (ancestors1.count(current)) return current;

        try {
            std::vector<char> raw = storage::read_object(current);
            auto null_pos = std::find(raw.begin(), raw.end(), '\0');
            if (null_pos == raw.end()) continue;
            std::vector<char> payload(null_pos + 1, raw.end());
            Commit c = parse_commit(payload);
            for (const auto& p : c.parent_hashes) q.push(p);
        } catch (...) {}
    }

    return "";
}

static std::string get_blob_content(const std::string& sha) {
    if (sha.empty()) return "";
    try {
        std::vector<char> data = cat_file(sha);
        return std::string(data.begin(), data.end());
    } catch (...) {
        return "";
    }
}

static std::string merge_file_content(const std::string& base, const std::string& ours,
                                      const std::string& theirs, bool& conflict) {
    if (ours == theirs) { conflict = false; return ours; }
    if (ours == base) { conflict = false; return theirs; }
    if (theirs == base) { conflict = false; return ours; }

    conflict = true;
    std::string result;
    result += "<<<<<<< HEAD\n";
    result += ours;
    if (!ours.empty() && ours.back() != '\n') result += "\n";
    result += "=======\n";
    result += theirs;
    if (!theirs.empty() && theirs.back() != '\n') result += "\n";
    result += ">>>>>>> merge\n";
    return result;
}

void merge(const std::string& target) {
    std::string head_ref = read_head();
    std::string head_sha = (head_ref.length() == 40) ? head_ref : resolve_ref(head_ref);

    std::string target_sha = resolve_ref("refs/heads/" + target);
    if (target_sha.empty()) {
        std::cerr << "merge: " << target << " - not something we can merge\n";
        return;
    }

    if (head_sha == target_sha) {
        std::cout << "Already up to date.\n";
        return;
    }

    if (is_ancestor(target_sha, head_sha)) {
        std::cout << "Already up to date.\n";
        return;
    }

    if (is_ancestor(head_sha, target_sha)) {
        std::cout << "Updating " << head_sha.substr(0, 7) << ".." << target_sha.substr(0, 7) << "\n";
        std::cout << "Fast-forward\n";

        std::string old_sha = head_sha;
        if (head_ref.length() != 40) {
            update_ref(head_ref, target_sha);
        } else {
            update_ref("HEAD", target_sha);
        }
        append_reflog("HEAD", old_sha, target_sha, "merge " + target + ": Fast-forward");
        checkout(target_sha);
        return;
    }

    std::string base_sha = find_merge_base(head_sha, target_sha);
    std::cout << "Merge made by the 'recursive' strategy.\n";

    auto get_commit_tree = [](const std::string& commit_sha) -> std::string {
        std::vector<char> raw = storage::read_object(commit_sha);
        auto null_pos = std::find(raw.begin(), raw.end(), '\0');
        std::vector<char> payload(null_pos + 1, raw.end());
        Commit c = parse_commit(payload);
        return c.tree_hash;
    };

    std::string base_tree = base_sha.empty() ? "" : get_commit_tree(base_sha);
    std::string our_tree = get_commit_tree(head_sha);
    std::string their_tree = get_commit_tree(target_sha);

    auto file_map = [](const std::string& tree_sha) -> std::unordered_map<std::string, std::string> {
        std::unordered_map<std::string, std::string> m;
        if (tree_sha.empty()) return m;
        std::vector<TreeFileData> files = get_tree_files(tree_sha);
        for (const auto& f : files) m[f.path] = f.sha1;
        return m;
    };

    auto base_files = file_map(base_tree);
    auto our_files = file_map(our_tree);
    auto their_files = file_map(their_tree);

    std::unordered_set<std::string> all_paths;
    for (const auto& kv : base_files) all_paths.insert(kv.first);
    for (const auto& kv : our_files) all_paths.insert(kv.first);
    for (const auto& kv : their_files) all_paths.insert(kv.first);

    bool has_conflicts = false;

    for (const auto& path : all_paths) {
        std::string base_sha = base_files.count(path) ? base_files[path] : "";
        std::string our_sha = our_files.count(path) ? our_files[path] : "";
        std::string their_sha = their_files.count(path) ? their_files[path] : "";

        if (our_sha == their_sha) continue;

        std::string base_content = get_blob_content(base_sha);
        std::string our_content = get_blob_content(our_sha);
        std::string their_content = get_blob_content(their_sha);

        bool conflict = false;
        std::string merged = merge_file_content(base_content, our_content, their_content, conflict);

        if (conflict) {
            has_conflicts = true;
            std::cout << "CONFLICT (content): Merge conflict in " << path << "\n";
        }

        fs::path file_path(path);
        fs::create_directories(file_path.parent_path());
        std::ofstream out(file_path, std::ios::binary);
        out << merged;
    }

    if (has_conflicts) {
        std::cout << "Automatic merge failed; fix conflicts and then commit the result.\n";
        return;
    }

    std::string tree_sha = write_tree();
    std::vector<std::string> parents = {head_sha, target_sha};
    std::string merge_sha = commit_tree(tree_sha, parents, "Merge branch '" + target + "'");

    if (head_ref.length() != 40) {
        update_ref(head_ref, merge_sha);
    } else {
        update_ref("HEAD", merge_sha);
    }
    append_reflog("HEAD", head_sha, merge_sha, "merge " + target);
    std::cout << "Merge made successfully: " << merge_sha.substr(0, 7) << "\n";
}

}
}
