#include "gc.h"
#include "../refs/refs.h"
#include "../objects/commit.h"
#include "../objects/tree.h"
#include "../../storage/disk.h"
#include <filesystem>
#include <unordered_set>
#include <queue>
#include <iostream>
#include <algorithm>

namespace fs = std::filesystem;

namespace mygit {
namespace core {

void gc() {
    std::cout << "Starting Garbage Collection...\n";
    std::unordered_set<std::string> reachable;
    std::queue<std::string> q;

    // 1. Get all refs
    auto add_refs = [&](const std::string& prefix) {
        fs::path p = fs::path(".git") / prefix;
        if (fs::exists(p)) {
            for (const auto& entry : fs::recursive_directory_iterator(p)) {
                if (entry.is_regular_file()) {
                    std::string ref_path = prefix + "/" + entry.path().filename().string();
                    std::string sha = resolve_ref(ref_path);
                    if (!sha.empty()) {
                        q.push(sha);
                    }
                }
            }
        }
    };

    add_refs("refs/heads");
    add_refs("refs/tags");
    
    std::string head_sha = resolve_ref("HEAD");
    if (!head_sha.empty()) q.push(head_sha);

    // 2. Traverse Graph
    std::cout << "Traversing commit graph...\n";
    while (!q.empty()) {
        std::string current = q.front();
        q.pop();

        if (reachable.count(current)) continue;
        reachable.insert(current);

        try {
            std::vector<char> raw = storage::read_object(current);
            auto null_pos = std::find(raw.begin(), raw.end(), '\0');
            if (null_pos == raw.end()) continue;

            std::string type(raw.begin(), std::find(raw.begin(), null_pos, ' '));
            
            if (type == "commit") {
                std::vector<char> payload(null_pos + 1, raw.end());
                Commit c = parse_commit(payload);
                if (!c.tree_hash.empty()) q.push(c.tree_hash);
                for (const auto& p : c.parent_hashes) q.push(p);
            } else if (type == "tree") {
                std::vector<char> payload(null_pos + 1, raw.end());
                std::vector<TreeEntry> entries = parse_tree(raw);
                for (const auto& e : entries) {
                    q.push(e.sha1);
                }
            }
            // Blobs have no outgoing edges
        } catch (...) {
            // Ignore missing objects during traversal
        }
    }

    std::cout << "Found " << reachable.size() << " reachable objects.\n";

    // 3. Sweep
    int deleted = 0;
    fs::path obj_dir = fs::path(".git") / "objects";
    if (fs::exists(obj_dir)) {
        for (const auto& dir : fs::directory_iterator(obj_dir)) {
            if (!dir.is_directory() || dir.path().filename().string() == "info" || dir.path().filename().string() == "pack") continue;

            std::string prefix = dir.path().filename().string();
            for (const auto& file : fs::directory_iterator(dir.path())) {
                std::string hash = prefix + file.path().filename().string();
                if (reachable.find(hash) == reachable.end()) {
                    fs::remove(file.path());
                    deleted++;
                }
            }
        }
    }

    std::cout << "Garbage Collection complete. Deleted " << deleted << " unreachable objects.\n";
}

}
}
