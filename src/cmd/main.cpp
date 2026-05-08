#include "../core/config/repository.h"
#include "../core/objects/blob.h"
#include "../core/objects/tree.h"
#include "../core/objects/commit.h"
#include "../core/refs/refs.h"
#include "../core/index/index.h"
#include "../core/ops/network.h"
#include "../core/ops/checkout.h"
#include "../core/ops/merge.h"
#include "../core/ops/gc.h"
#include "../core/config/config.h"
#include "../core/config/ignore.h"
#include "../core/refs/reflog.h"
#include "../util/diff.h"
#include "../storage/disk.h"
#include "../storage/pack.h"
#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <queue>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

void print_usage() {
    std::cout << "Usage: mygit <command> [<args>]\n";
    std::cout << "  init\n";
    std::cout << "  add <file>\n";
    std::cout << "  ls-files\n";
    std::cout << "  hash-object [-w] <file>\n";
    std::cout << "  cat-file -p <object>\n";
    std::cout << "  write-tree\n";
    std::cout << "  commit-tree <tree_sha> [-p <parent_sha>] -m <message>\n";
    std::cout << "  commit -m <message>\n";
    std::cout << "  log\n";
    std::cout << "  branch <name>\n";
    std::cout << "  tag <name>\n";
    std::cout << "  checkout <branch_or_commit>\n";
    std::cout << "  clone <url> <dir>\n";
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    std::string command = argv[1];

    try {
        if (command == "init") {
            mygit::core::init_repo();
        } else if (command == "add") {
            if (argc < 3) return 1;
            std::string path = argv[2];
            
            mygit::core::Index index;
            index.read();

            std::vector<char> file_data = mygit::storage::read_file(path);
            std::string sha1 = mygit::core::hash_object(file_data, true);

            index.add(path, sha1);
            index.write();
        } else if (command == "ls-files") {
            mygit::core::Index index;
            index.read();
            for (const auto& entry : index.get_entries()) {
                std::cout << entry.path << "\n";
            }
        } else if (command == "hash-object") {
            bool write_to_db = false;
            std::string file_path = "";
            for (int i = 2; i < argc; ++i) {
                if (std::strcmp(argv[i], "-w") == 0) write_to_db = true;
                else file_path = argv[i];
            }
            if (file_path.empty()) return 1;
            std::vector<char> file_data = mygit::storage::read_file(file_path);
            std::cout << mygit::core::hash_object(file_data, write_to_db) << "\n";
        } else if (command == "cat-file") {
            if (argc < 4 || std::strcmp(argv[2], "-p") != 0) return 1;
            std::vector<char> content = mygit::core::cat_file(argv[3]);
            std::cout.write(content.data(), content.size());
        } else if (command == "write-tree") {
            std::cout << mygit::core::write_tree() << "\n";
        } else if (command == "commit-tree") {
            if (argc < 3) return 1;
            std::string tree_sha = argv[2];
            std::vector<std::string> parents;
            std::string message;
            for (int i = 3; i < argc; ++i) {
                if (std::strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
                    parents.push_back(argv[++i]);
                } else if (std::strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
                    message = argv[++i];
                }
            }
            std::cout << mygit::core::commit_tree(tree_sha, parents, message) << "\n";
        } else if (command == "commit") {
            std::string message;
            bool amend = false;
            for (int i = 2; i < argc; ++i) {
                if (std::strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
                    message = argv[++i];
                } else if (std::strcmp(argv[i], "--amend") == 0) {
                    amend = true;
                }
            }
            
            std::string tree_sha = mygit::core::write_tree();
            std::string head_ref = mygit::core::read_head();
            std::vector<std::string> parents;
            
            std::string parent_sha;
            if (head_ref.length() == 40) {
                parent_sha = head_ref;
            } else {
                parent_sha = mygit::core::resolve_ref(head_ref);
            }
            
            if (amend && !parent_sha.empty()) {
                std::vector<char> commit_data = mygit::storage::read_object(parent_sha);
                auto null_pos = std::find(commit_data.begin(), commit_data.end(), '\0');
                if (null_pos != commit_data.end()) commit_data.erase(commit_data.begin(), null_pos + 1);
                mygit::core::Commit old_commit = mygit::core::parse_commit(commit_data);
                parents = old_commit.parent_hashes;
                if (message.empty()) message = old_commit.message;
            } else {
                if (message.empty()) {
                    std::cerr << "Commit message required\n";
                    return 1;
                }
                if (!parent_sha.empty()) parents.push_back(parent_sha);
            }
            
            std::string commit_sha = mygit::core::commit_tree(tree_sha, parents, message);
            
            if (head_ref.length() == 40) {
                mygit::core::update_ref("HEAD", commit_sha);
            } else {
                mygit::core::update_ref(head_ref, commit_sha);
            }
            
            std::cout << "[" << head_ref << " " << commit_sha.substr(0, 7) << "] " << message << "\n";
        } else if (command == "branch") {
            if (argc < 3) return 1;
            std::string name = argv[2];
            std::string head_ref = mygit::core::read_head();
            std::string commit_sha = (head_ref.length() == 40) ? head_ref : mygit::core::resolve_ref(head_ref);
            if (commit_sha.empty()) {
                std::cerr << "Cannot create branch: HEAD is empty\n";
                return 1;
            }
            mygit::core::update_ref("refs/heads/" + name, commit_sha);
            std::cout << "Created branch " << name << "\n";
        } else if (command == "tag") {
            if (argc < 3) return 1;
            std::string name = argv[2];
            std::string head_ref = mygit::core::read_head();
            std::string commit_sha = (head_ref.length() == 40) ? head_ref : mygit::core::resolve_ref(head_ref);
            if (commit_sha.empty()) {
                std::cerr << "Cannot create tag: HEAD is empty\n";
                return 1;
            }
            mygit::core::update_ref("refs/tags/" + name, commit_sha);
            std::cout << "Created tag " << name << "\n";
        } else if (command == "checkout") {
            if (argc < 3) return 1;
            
            if (std::strcmp(argv[2], "-b") == 0) {
                if (argc < 4) return 1;
                std::string name = argv[3];
                std::string head_ref = mygit::core::read_head();
                std::string commit_sha = (head_ref.length() == 40) ? head_ref : mygit::core::resolve_ref(head_ref);
                if (commit_sha.empty()) {
                    std::cerr << "Cannot create branch: HEAD is empty\n";
                    return 1;
                }
                mygit::core::update_ref("refs/heads/" + name, commit_sha);
                mygit::core::checkout(name);
            } else {
                std::string target = argv[2];
                mygit::core::checkout(target);
            }
        } else if (command == "mv") {
            if (argc < 4) return 1;
            std::string old_path = argv[2];
            std::string new_path = argv[3];

            if (!fs::exists(old_path)) {
                std::cerr << "fatal: bad source, source=" << old_path << "\n";
                return 1;
            }

            fs::rename(old_path, new_path);

            mygit::core::Index index;
            index.read();
            
            // Re-hash and add the new file, then remove the old file
            std::vector<char> file_data = mygit::storage::read_file(new_path);
            std::string sha1 = mygit::core::hash_object(file_data, true);
            
            index.remove(old_path);
            index.add(new_path, sha1);
            index.write();
            
            std::cout << "Renamed '" << old_path << "' -> '" << new_path << "'\n";
        } else if (command == "log") {
            std::string current_sha;
            std::string head_ref = mygit::core::read_head();
            if (head_ref.length() == 40) {
                current_sha = head_ref;
            } else {
                current_sha = mygit::core::resolve_ref(head_ref);
            }

            if (current_sha.empty()) {
                std::cout << "No commits yet\n";
                return 0;
            }

            std::unordered_set<std::string> visited;
            std::queue<std::string> q;
            q.push(current_sha);

            while (!q.empty()) {
                std::string sha = q.front();
                q.pop();

                if (visited.count(sha)) continue;
                visited.insert(sha);

                std::vector<char> raw_data = mygit::storage::read_object(sha);
                auto null_pos = std::find(raw_data.begin(), raw_data.end(), '\0');
                if (null_pos != raw_data.end()) {
                    raw_data.erase(raw_data.begin(), null_pos + 1);
                }

                mygit::core::Commit commit = mygit::core::parse_commit(raw_data);

                std::cout << "commit " << sha << "\n";
                std::cout << "Author: " << commit.author << "\n";
                std::cout << "\n    " << commit.message << "\n\n";

                for (const auto& p : commit.parent_hashes) {
                    q.push(p);
                }
            }
        } else if (command == "diff") {
            if (argc < 4) return 1;
            std::string hash1 = argv[2];
            std::string hash2 = argv[3];

            std::vector<char> data1 = mygit::core::cat_file(hash1);
            std::vector<char> data2 = mygit::core::cat_file(hash2);

            std::string str1(data1.begin(), data1.end());
            std::string str2(data2.begin(), data2.end());

            std::vector<std::string> lines1 = mygit::util::split_lines(str1);
            std::vector<std::string> lines2 = mygit::util::split_lines(str2);

            std::vector<mygit::util::Edit> script = mygit::util::compute_diff(lines1, lines2);

            for (const auto& edit : script) {
                if (edit.type == '+') {
                    std::cout << "\033[32m" << edit.type << edit.line << "\033[0m\n";
                } else if (edit.type == '-') {
                    std::cout << "\033[31m" << edit.type << edit.line << "\033[0m\n";
                } else {
                    std::cout << " " << edit.line << "\n";
                }
            }
        } else if (command == "status") {
            std::string head_ref = mygit::core::read_head();
            if (head_ref.length() == 40) {
                std::cout << "HEAD detached at " << head_ref.substr(0, 7) << "\n";
            } else {
                std::cout << "On branch " << head_ref.substr(11) << "\n";
            }

            mygit::core::Index index;
            index.read();
            std::vector<mygit::core::IndexEntry> tracked = index.get_entries();

            std::vector<std::string> untracked;
            std::vector<std::string> modified;
            std::vector<std::string> staged;

            // Find untracked and modified
            for (const auto& entry : fs::recursive_directory_iterator(".")) {
                if (!entry.is_regular_file()) continue;
                std::string path = entry.path().lexically_relative(".").string();
                std::replace(path.begin(), path.end(), '\\', '/');
                
                if (path.find(".git/") == 0) continue;
                if (mygit::core::is_ignored(path)) continue;

                auto it = std::find_if(tracked.begin(), tracked.end(), [&](const mygit::core::IndexEntry& e) {
                    return e.path == path;
                });

                if (it == tracked.end()) {
                    untracked.push_back(path);
                } else {
                    std::vector<char> file_data = mygit::storage::read_file(path);
                    std::string current_sha = mygit::core::hash_object(file_data, false);
                    std::string index_sha;
                    const char* hex_chars = "0123456789abcdef";
                    for (unsigned char c : it->sha1) {
                        index_sha.push_back(hex_chars[c >> 4]);
                        index_sha.push_back(hex_chars[c & 15]);
                    }
                    if (current_sha != index_sha) {
                        modified.push_back(path);
                    }
                    staged.push_back(path); // Simplification: we list all tracked as staged
                }
            }

            std::cout << "\nChanges to be committed:\n  (use \"mygit rm --cached <file>...\" to unstage)\n";
            for (const auto& f : staged) {
                std::cout << "\t\033[32mstaged:     " << f << "\033[0m\n";
            }

            if (!modified.empty()) {
                std::cout << "\nChanges not staged for commit:\n  (use \"mygit add <file>...\" to update what will be committed)\n";
                for (const auto& f : modified) {
                    std::cout << "\t\033[31mmodified:   " << f << "\033[0m\n";
                }
            }

            if (!untracked.empty()) {
                std::cout << "\nUntracked files:\n  (use \"mygit add <file>...\" to include in what will be committed)\n";
                for (const auto& f : untracked) {
                    std::cout << "\t\033[31m" << f << "\033[0m\n";
                }
            }
        } else if (command == "rm") {
            if (argc < 3) return 1;
            bool cached = false;
            std::string path;
            for (int i = 2; i < argc; ++i) {
                if (std::strcmp(argv[i], "--cached") == 0) cached = true;
                else path = argv[i];
            }
            if (path.empty()) return 1;

            mygit::core::Index index;
            index.read();
            index.remove(path);
            index.write();

            if (!cached) {
                fs::remove(path);
            }
            std::cout << "rm '" << path << "'\n";
        } else if (command == "reset") {
            if (argc < 3) return 1;
            bool hard = false;
            std::string target;
            for (int i = 2; i < argc; ++i) {
                if (std::strcmp(argv[i], "--hard") == 0) hard = true;
                else target = argv[i];
            }
            if (target.empty()) return 1;

            std::string target_sha = target;
            if (target.length() != 40) {
                target_sha = mygit::core::resolve_ref("refs/heads/" + target);
                if (target_sha.empty()) target_sha = mygit::core::resolve_ref("refs/tags/" + target);
            }

            if (target_sha.empty()) {
                std::cerr << "error: unknown target " << target << "\n";
                return 1;
            }

            std::string head_ref = mygit::core::read_head();
            if (head_ref.length() != 40) {
                mygit::core::update_ref(head_ref, target_sha);
            } else {
                mygit::core::update_ref("HEAD", target_sha);
            }

            if (hard) {
                mygit::core::checkout(target);
            } else {
                std::cout << "Unstaged changes after reset:\n";
            }
            std::cout << "HEAD is now at " << target_sha.substr(0, 7) << "\n";
        } else if (command == "clone") {
            if (argc < 4) {
                std::cerr << "Usage: mygit clone <url> <dir>\n";
                return 1;
            }
            mygit::core::clone_repo(argv[2], argv[3]);
        } else if (command == "gc") {
            mygit::core::gc();
        } else if (command == "merge") {
            if (argc < 3) return 1;
            mygit::core::merge(argv[2]);
        } else if (command == "remote") {
            if (argc >= 5 && std::string(argv[2]) == "add") {
                std::string name = argv[3];
                std::string url = argv[4];
                mygit::core::set_config("remote." + name + ".url", url);
                std::cout << "Added remote '" << name << "'\n";
            }
        } else if (command == "stash") {
            std::string sub = (argc >= 3) ? argv[2] : "push";
            if (sub == "push") {
                std::string tree_sha = mygit::core::write_tree();
                std::string head_ref = mygit::core::read_head();
                std::string parent_sha = (head_ref.length() == 40) ? head_ref : mygit::core::resolve_ref(head_ref);
                
                std::vector<std::string> parents;
                if (!parent_sha.empty()) parents.push_back(parent_sha);
                
                std::string stash_sha = mygit::core::commit_tree(tree_sha, parents, "WIP on " + head_ref);
                mygit::core::update_ref("refs/stash", stash_sha);
                
                if (!parent_sha.empty()) {
                    mygit::core::checkout(parent_sha);
                }
                std::cout << "Saved working directory and index state WIP\n";
            } else if (sub == "pop") {
                std::string stash_sha = mygit::core::resolve_ref("refs/stash");
                if (stash_sha.empty()) {
                    std::cout << "No stash entries found.\n";
                    return 1;
                }
                mygit::core::checkout(stash_sha);
                fs::remove(fs::path(".git") / "refs" / "stash");
                std::cout << "Dropped refs/stash (" << stash_sha.substr(0, 7) << ")\n";
            }
        } else if (command == "show") {
            std::string target_sha;
            if (argc >= 3) {
                target_sha = argv[2];
                if (target_sha.length() != 40) {
                    std::string resolved = mygit::core::resolve_ref("refs/heads/" + target_sha);
                    if (resolved.empty()) resolved = mygit::core::resolve_ref("refs/tags/" + target_sha);
                    if (!resolved.empty()) target_sha = resolved;
                }
            } else {
                std::string head_ref = mygit::core::read_head();
                target_sha = (head_ref.length() == 40) ? head_ref : mygit::core::resolve_ref(head_ref);
            }

            if (target_sha.empty()) {
                std::cerr << "fatal: bad object\n";
                return 1;
            }

            std::vector<char> raw_data = mygit::storage::read_object(target_sha);
            auto null_pos = std::find(raw_data.begin(), raw_data.end(), '\0');
            if (null_pos != raw_data.end()) raw_data.erase(raw_data.begin(), null_pos + 1);

            mygit::core::Commit commit = mygit::core::parse_commit(raw_data);
            std::cout << "\033[33mcommit " << target_sha << "\033[0m\n";
            std::cout << "Author: " << commit.author << "\n";
            std::cout << "\n    " << commit.message << "\n\n";

            if (!commit.parent_hashes.empty()) {
                std::string parent_sha = commit.parent_hashes[0];
                auto get_tree = [](const std::string& sha) -> std::string {
                    std::vector<char> r = mygit::storage::read_object(sha);
                    auto np = std::find(r.begin(), r.end(), '\0');
                    std::vector<char> p(np + 1, r.end());
                    return mygit::core::parse_commit(p).tree_hash;
                };

                auto parent_files = mygit::core::get_tree_files(get_tree(parent_sha));
                auto current_files = mygit::core::get_tree_files(commit.tree_hash);

                std::unordered_map<std::string, std::string> parent_map;
                for (const auto& f : parent_files) parent_map[f.path] = f.sha1;
                std::unordered_map<std::string, std::string> current_map;
                for (const auto& f : current_files) current_map[f.path] = f.sha1;

                std::unordered_set<std::string> all_paths;
                for (const auto& kv : parent_map) all_paths.insert(kv.first);
                for (const auto& kv : current_map) all_paths.insert(kv.first);

                for (const auto& path : all_paths) {
                    bool in_parent = parent_map.count(path);
                    bool in_current = current_map.count(path);

                    if (in_parent && in_current && parent_map[path] != current_map[path]) {
                        std::cout << "diff --git a/" << path << " b/" << path << "\n";
                        std::vector<char> d1 = mygit::core::cat_file(parent_map[path]);
                        std::vector<char> d2 = mygit::core::cat_file(current_map[path]);
                        auto l1 = mygit::util::split_lines(std::string(d1.begin(), d1.end()));
                        auto l2 = mygit::util::split_lines(std::string(d2.begin(), d2.end()));
                        auto edits = mygit::util::compute_diff(l1, l2);
                        for (const auto& edit : edits) {
                            if (edit.type == '+') std::cout << "\033[32m+" << edit.line << "\033[0m\n";
                            else if (edit.type == '-') std::cout << "\033[31m-" << edit.line << "\033[0m\n";
                            else std::cout << " " << edit.line << "\n";
                        }
                    } else if (!in_parent && in_current) {
                        std::cout << "\033[32mnew file: " << path << "\033[0m\n";
                    } else if (in_parent && !in_current) {
                        std::cout << "\033[31mdeleted: " << path << "\033[0m\n";
                    }
                }
            }
        } else if (command == "cherry-pick") {
            if (argc < 3) return 1;
            std::string pick_sha = argv[2];

            std::vector<char> raw = mygit::storage::read_object(pick_sha);
            auto np = std::find(raw.begin(), raw.end(), '\0');
            if (np != raw.end()) raw.erase(raw.begin(), np + 1);
            mygit::core::Commit pick_commit = mygit::core::parse_commit(raw);

            if (pick_commit.parent_hashes.empty()) {
                std::cerr << "Cannot cherry-pick a root commit\n";
                return 1;
            }

            std::string parent_sha = pick_commit.parent_hashes[0];
            auto get_tree = [](const std::string& sha) -> std::string {
                std::vector<char> r = mygit::storage::read_object(sha);
                auto np2 = std::find(r.begin(), r.end(), '\0');
                std::vector<char> p(np2 + 1, r.end());
                return mygit::core::parse_commit(p).tree_hash;
            };

            auto parent_files = mygit::core::get_tree_files(get_tree(parent_sha));
            auto pick_files = mygit::core::get_tree_files(pick_commit.tree_hash);

            std::unordered_map<std::string, std::string> parent_map;
            for (const auto& f : parent_files) parent_map[f.path] = f.sha1;
            std::unordered_map<std::string, std::string> pick_map;
            for (const auto& f : pick_files) pick_map[f.path] = f.sha1;

            for (const auto& kv : pick_map) {
                bool changed = !parent_map.count(kv.first) || parent_map[kv.first] != kv.second;
                if (changed) {
                    std::vector<char> content = mygit::core::cat_file(kv.second);
                    fs::path fp(kv.first);
                    fs::create_directories(fp.parent_path());
                    std::ofstream out(fp, std::ios::binary);
                    out.write(content.data(), content.size());
                }
            }

            for (const auto& kv : parent_map) {
                if (!pick_map.count(kv.first)) {
                    fs::remove(kv.first);
                }
            }

            std::string tree_sha = mygit::core::write_tree();
            std::string head_ref = mygit::core::read_head();
            std::string head_sha = (head_ref.length() == 40) ? head_ref : mygit::core::resolve_ref(head_ref);

            std::vector<std::string> parents;
            if (!head_sha.empty()) parents.push_back(head_sha);

            std::string new_sha = mygit::core::commit_tree(tree_sha, parents, pick_commit.message);

            if (head_ref.length() != 40) {
                mygit::core::update_ref(head_ref, new_sha);
            } else {
                mygit::core::update_ref("HEAD", new_sha);
            }
            mygit::core::append_reflog("HEAD", head_sha, new_sha, "cherry-pick: " + pick_commit.message);
            std::cout << "[" << new_sha.substr(0, 7) << "] " << pick_commit.message << "\n";
        } else if (command == "revert") {
            if (argc < 3) return 1;
            std::string revert_sha = argv[2];

            std::vector<char> raw = mygit::storage::read_object(revert_sha);
            auto np = std::find(raw.begin(), raw.end(), '\0');
            if (np != raw.end()) raw.erase(raw.begin(), np + 1);
            mygit::core::Commit revert_commit = mygit::core::parse_commit(raw);

            if (revert_commit.parent_hashes.empty()) {
                std::cerr << "Cannot revert a root commit\n";
                return 1;
            }

            std::string parent_sha = revert_commit.parent_hashes[0];
            auto get_tree = [](const std::string& sha) -> std::string {
                std::vector<char> r = mygit::storage::read_object(sha);
                auto np2 = std::find(r.begin(), r.end(), '\0');
                std::vector<char> p(np2 + 1, r.end());
                return mygit::core::parse_commit(p).tree_hash;
            };

            auto revert_files = mygit::core::get_tree_files(revert_commit.tree_hash);
            auto parent_files = mygit::core::get_tree_files(get_tree(parent_sha));

            std::unordered_map<std::string, std::string> revert_map;
            for (const auto& f : revert_files) revert_map[f.path] = f.sha1;
            std::unordered_map<std::string, std::string> parent_map;
            for (const auto& f : parent_files) parent_map[f.path] = f.sha1;

            for (const auto& kv : parent_map) {
                bool was_changed = !revert_map.count(kv.first) || revert_map[kv.first] != kv.second;
                if (was_changed) {
                    std::vector<char> content = mygit::core::cat_file(kv.second);
                    fs::path fp(kv.first);
                    fs::create_directories(fp.parent_path());
                    std::ofstream out(fp, std::ios::binary);
                    out.write(content.data(), content.size());
                }
            }

            for (const auto& kv : revert_map) {
                if (!parent_map.count(kv.first)) {
                    fs::remove(kv.first);
                }
            }

            std::string tree_sha = mygit::core::write_tree();
            std::string head_ref = mygit::core::read_head();
            std::string head_sha = (head_ref.length() == 40) ? head_ref : mygit::core::resolve_ref(head_ref);

            std::vector<std::string> parents;
            if (!head_sha.empty()) parents.push_back(head_sha);

            std::string msg = "Revert \"" + revert_commit.message + "\"";
            std::string new_sha = mygit::core::commit_tree(tree_sha, parents, msg);

            if (head_ref.length() != 40) {
                mygit::core::update_ref(head_ref, new_sha);
            } else {
                mygit::core::update_ref("HEAD", new_sha);
            }
            mygit::core::append_reflog("HEAD", head_sha, new_sha, "revert: " + revert_commit.message);
            std::cout << "[" << new_sha.substr(0, 7) << "] " << msg << "\n";
        } else if (command == "rebase") {
            if (argc < 3) return 1;
            std::string onto_branch = argv[2];
            std::string onto_sha = mygit::core::resolve_ref("refs/heads/" + onto_branch);
            if (onto_sha.empty()) {
                std::cerr << "fatal: invalid upstream '" << onto_branch << "'\n";
                return 1;
            }

            std::string head_ref = mygit::core::read_head();
            std::string head_sha = (head_ref.length() == 40) ? head_ref : mygit::core::resolve_ref(head_ref);

            std::string base_sha = mygit::core::find_merge_base(head_sha, onto_sha);

            std::vector<std::string> to_replay;
            std::string current = head_sha;
            while (current != base_sha && !current.empty()) {
                to_replay.push_back(current);
                std::vector<char> raw = mygit::storage::read_object(current);
                auto np = std::find(raw.begin(), raw.end(), '\0');
                std::vector<char> payload(np + 1, raw.end());
                mygit::core::Commit c = mygit::core::parse_commit(payload);
                current = c.parent_hashes.empty() ? "" : c.parent_hashes[0];
            }
            std::reverse(to_replay.begin(), to_replay.end());

            std::cout << "Rebasing " << to_replay.size() << " commits onto " << onto_sha.substr(0, 7) << "\n";

            std::string new_parent = onto_sha;
            auto get_tree = [](const std::string& sha) -> std::string {
                std::vector<char> r = mygit::storage::read_object(sha);
                auto np2 = std::find(r.begin(), r.end(), '\0');
                std::vector<char> p(np2 + 1, r.end());
                return mygit::core::parse_commit(p).tree_hash;
            };

            for (const auto& commit_sha : to_replay) {
                std::vector<char> raw = mygit::storage::read_object(commit_sha);
                auto np = std::find(raw.begin(), raw.end(), '\0');
                std::vector<char> payload(np + 1, raw.end());
                mygit::core::Commit c = mygit::core::parse_commit(payload);

                std::string old_parent = c.parent_hashes.empty() ? "" : c.parent_hashes[0];
                auto old_parent_files = old_parent.empty() ?
                    std::vector<mygit::core::TreeFileData>{} :
                    mygit::core::get_tree_files(get_tree(old_parent));
                auto commit_files = mygit::core::get_tree_files(c.tree_hash);

                std::unordered_map<std::string, std::string> op_map;
                for (const auto& f : old_parent_files) op_map[f.path] = f.sha1;

                mygit::core::checkout(new_parent);

                for (const auto& f : commit_files) {
                    bool changed = !op_map.count(f.path) || op_map[f.path] != f.sha1;
                    if (changed) {
                        std::vector<char> content = mygit::core::cat_file(f.sha1);
                        fs::path fp(f.path);
                        fs::create_directories(fp.parent_path());
                        std::ofstream out(fp, std::ios::binary);
                        out.write(content.data(), content.size());
                    }
                }

                std::string tree_sha = mygit::core::write_tree();
                std::vector<std::string> parents = {new_parent};
                new_parent = mygit::core::commit_tree(tree_sha, parents, c.message);
                std::cout << "  Applied: " << new_parent.substr(0, 7) << " " << c.message << "\n";
            }

            std::string old_head = head_sha;
            if (head_ref.length() != 40) {
                mygit::core::update_ref(head_ref, new_parent);
            } else {
                mygit::core::update_ref("HEAD", new_parent);
            }
            mygit::core::checkout(new_parent);
            mygit::core::append_reflog("HEAD", old_head, new_parent, "rebase finished: onto " + onto_branch);
            std::cout << "Successfully rebased onto " << onto_branch << "\n";
        } else if (command == "blame") {
            if (argc < 3) return 1;
            std::string file_path = argv[2];
            std::string norm_path = file_path;
            std::replace(norm_path.begin(), norm_path.end(), '\\', '/');

            std::string head_ref = mygit::core::read_head();
            std::string current_sha = (head_ref.length() == 40) ? head_ref : mygit::core::resolve_ref(head_ref);

            struct BlameLine { std::string sha; std::string author; std::string text; };
            std::vector<BlameLine> blame_lines;

            std::vector<std::string> commits;
            std::string walk = current_sha;
            while (!walk.empty()) {
                commits.push_back(walk);
                std::vector<char> raw = mygit::storage::read_object(walk);
                auto np = std::find(raw.begin(), raw.end(), '\0');
                std::vector<char> payload(np + 1, raw.end());
                mygit::core::Commit c = mygit::core::parse_commit(payload);
                walk = c.parent_hashes.empty() ? "" : c.parent_hashes[0];
            }

            auto get_tree = [](const std::string& sha) -> std::string {
                std::vector<char> r = mygit::storage::read_object(sha);
                auto np2 = std::find(r.begin(), r.end(), '\0');
                std::vector<char> p(np2 + 1, r.end());
                return mygit::core::parse_commit(p).tree_hash;
            };

            auto get_file_sha = [&](const std::string& tree_sha) -> std::string {
                auto files = mygit::core::get_tree_files(tree_sha);
                for (const auto& f : files) {
                    if (f.path == norm_path) return f.sha1;
                }
                return "";
            };

            std::string file_sha = get_file_sha(get_tree(current_sha));
            if (file_sha.empty()) {
                std::cerr << "fatal: no such path '" << file_path << "' in HEAD\n";
                return 1;
            }
            std::vector<char> file_data = mygit::core::cat_file(file_sha);
            std::vector<std::string> current_lines = mygit::util::split_lines(std::string(file_data.begin(), file_data.end()));

            blame_lines.resize(current_lines.size());
            for (size_t i = 0; i < current_lines.size(); ++i) {
                blame_lines[i].text = current_lines[i];
                blame_lines[i].sha = commits[0].substr(0, 8);
                blame_lines[i].author = "unknown";
            }

            for (size_t ci = 0; ci < commits.size() - 1; ++ci) {
                std::string this_sha = get_file_sha(get_tree(commits[ci]));
                std::string prev_sha = get_file_sha(get_tree(commits[ci + 1]));

                if (this_sha == prev_sha) {
                    for (auto& bl : blame_lines) {
                        if (bl.sha == commits[ci].substr(0, 8)) {
                            bl.sha = commits[ci + 1].substr(0, 8);
                        }
                    }
                }
            }

            for (size_t i = 0; i < blame_lines.size(); ++i) {
                std::cout << blame_lines[i].sha << " " << (i + 1) << ") " << blame_lines[i].text << "\n";
            }
        } else if (command == "bisect") {
            if (argc < 3) return 1;
            std::string sub = argv[2];

            fs::path bisect_dir = fs::path(".git") / "bisect";

            if (sub == "start") {
                fs::create_directories(bisect_dir);
                std::cout << "Bisecting: ready to accept good/bad revisions.\n";
            } else if (sub == "bad") {
                std::string sha;
                if (argc >= 4) {
                    sha = argv[3];
                } else {
                    std::string head_ref = mygit::core::read_head();
                    sha = (head_ref.length() == 40) ? head_ref : mygit::core::resolve_ref(head_ref);
                }
                std::ofstream out(bisect_dir / "bad");
                out << sha << "\n";
                std::cout << "Marked " << sha.substr(0, 7) << " as bad.\n";
            } else if (sub == "good") {
                std::string sha;
                if (argc >= 4) {
                    sha = argv[3];
                } else {
                    std::string head_ref = mygit::core::read_head();
                    sha = (head_ref.length() == 40) ? head_ref : mygit::core::resolve_ref(head_ref);
                }
                std::ofstream out(bisect_dir / "good", std::ios::app);
                out << sha << "\n";
                std::cout << "Marked " << sha.substr(0, 7) << " as good.\n";

                std::ifstream bad_in(bisect_dir / "bad");
                std::string bad_sha;
                std::getline(bad_in, bad_sha);
                bad_in.close();

                if (!bad_sha.empty()) {
                    std::vector<std::string> history;
                    std::string walk = bad_sha;
                    while (!walk.empty() && walk != sha) {
                        history.push_back(walk);
                        try {
                            std::vector<char> raw = mygit::storage::read_object(walk);
                            auto np = std::find(raw.begin(), raw.end(), '\0');
                            std::vector<char> payload(np + 1, raw.end());
                            mygit::core::Commit c = mygit::core::parse_commit(payload);
                            walk = c.parent_hashes.empty() ? "" : c.parent_hashes[0];
                        } catch (...) { break; }
                    }

                    if (history.size() <= 1) {
                        std::cout << "First bad commit: " << bad_sha.substr(0, 7) << "\n";
                    } else {
                        size_t mid = history.size() / 2;
                        std::string mid_sha = history[mid];
                        mygit::core::checkout(mid_sha);
                        std::cout << "Bisecting: " << (history.size() / 2) << " revisions left to test.\n";
                        std::cout << "[" << mid_sha.substr(0, 7) << "] testing...\n";
                    }
                }
            } else if (sub == "reset") {
                fs::remove_all(bisect_dir);
                std::cout << "Bisect reset.\n";
            }
        } else if (command == "reflog") {
            std::string ref = "HEAD";
            auto entries = mygit::core::read_reflog(ref);
            if (entries.empty()) {
                std::cout << "No reflog entries.\n";
            } else {
                for (int i = entries.size() - 1; i >= 0; --i) {
                    std::cout << "\033[33m" << entries[i].new_sha.substr(0, 7) << "\033[0m "
                              << ref << "@{" << (entries.size() - 1 - i) << "}: "
                              << entries[i].action << "\n";
                }
            }
        } else if (command == "fetch") {
            if (argc < 3) {
                std::cerr << "Usage: mygit fetch <url>\n";
                return 1;
            }
            std::string url = argv[2];
            std::cout << "Fetching from " << url << "...\n";

            std::string refs_cmd = "curl -s -L \"" + url + "/info/refs?service=git-upload-pack\" > .git/fetch_refs.bin";
            std::system(refs_cmd.c_str());

            std::ifstream refs_file(".git/fetch_refs.bin", std::ios::binary);
            std::vector<std::pair<std::string, std::string>> remote_refs;

            if (refs_file) {
                std::string line;
                while (std::getline(refs_file, line)) {
                    if (line.length() > 44) {
                        size_t space = line.find(' ');
                        if (space != std::string::npos && space >= 44) {
                            std::string sha = line.substr(space - 40, 40);
                            std::string ref_name = line.substr(space + 1);
                            while (!ref_name.empty() && (ref_name.back() == '\r' || ref_name.back() == '\n'))
                                ref_name.pop_back();
                            remote_refs.push_back({sha, ref_name});
                        }
                    }
                }
                refs_file.close();
            }

            if (remote_refs.empty()) {
                std::cerr << "No refs found on remote.\n";
                fs::remove(".git/fetch_refs.bin");
                return 1;
            }

            std::string want_sha = remote_refs[0].first;

            bool already_have = false;
            try {
                mygit::storage::read_object(want_sha);
                already_have = true;
            } catch (...) {}

            if (!already_have) {
                std::ofstream req_file(".git/fetch_req.bin", std::ios::binary);
                req_file << "0032want " << want_sha << "\n" << "0000" << "0009done\n";
                req_file.close();

                std::string post_cmd = "curl -s -L -X POST -H \"Content-Type: application/x-git-upload-pack-request\" "
                                       "--data-binary @.git/fetch_req.bin \"" + url + "/git-upload-pack\" > .git/fetch_resp.bin";
                std::system(post_cmd.c_str());

                std::ifstream resp(".git/fetch_resp.bin", std::ios::binary | std::ios::ate);
                std::streamsize size = resp.tellg();
                resp.seekg(0, std::ios::beg);
                std::vector<char> resp_data(size);
                resp.read(resp_data.data(), size);
                resp.close();

                std::string pack_sig = "PACK";
                auto pack_it = std::search(resp_data.begin(), resp_data.end(), pack_sig.begin(), pack_sig.end());
                if (pack_it != resp_data.end()) {
                    std::ofstream pack_file(".git/fetch.pack", std::ios::binary);
                    pack_file.write(&*pack_it, std::distance(pack_it, resp_data.end()));
                    pack_file.close();

                    mygit::storage::unpack_packfile(".git/fetch.pack");
                    fs::remove(".git/fetch.pack");
                }
                fs::remove(".git/fetch_req.bin");
                fs::remove(".git/fetch_resp.bin");
            }

            for (const auto& ref : remote_refs) {
                if (ref.second.find("refs/") == 0) {
                    std::string remote_ref = "refs/remotes/origin/" + ref.second.substr(ref.second.rfind('/') + 1);
                    mygit::core::update_ref(remote_ref, ref.first);
                    std::cout << " * " << ref.second << " -> " << remote_ref << "\n";
                }
            }
            fs::remove(".git/fetch_refs.bin");
            std::cout << "Fetch complete.\n";
        } else {
            std::cerr << "Unknown command\n";
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
