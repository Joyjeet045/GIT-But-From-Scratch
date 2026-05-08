#include "checkout.h"
#include "../refs/refs.h"
#include "../objects/commit.h"
#include "../objects/tree.h"
#include "../index/index.h"
#include "../objects/blob.h"
#include "../../storage/disk.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>

namespace fs = std::filesystem;

namespace mygit {
namespace core {

void checkout(const std::string& target) {
    std::string target_sha;
    bool is_branch = false;
    
    if (target.length() == 40) {
        target_sha = target;
    } else {
        target_sha = resolve_ref("refs/heads/" + target);
        if (!target_sha.empty()) is_branch = true;
        else {
            target_sha = resolve_ref("refs/tags/" + target);
        }
    }
    
    if (target_sha.empty()) {
        throw std::runtime_error("error: pathspec '" + target + "' did not match any file(s) known to mygit");
    }
    
    std::vector<char> commit_data = storage::read_object(target_sha);
    auto null_pos = std::find(commit_data.begin(), commit_data.end(), '\0');
    if (null_pos != commit_data.end()) commit_data.erase(commit_data.begin(), null_pos + 1);
    Commit commit = parse_commit(commit_data);
    
    std::vector<TreeFileData> tree_files = get_tree_files(commit.tree_hash);
    
    Index index;
    index.clear();
    
    for (const auto& f : tree_files) {
        std::vector<char> blob_data = cat_file(f.sha1);
        
        fs::path p(f.path);
        if (p.has_parent_path()) {
            fs::create_directories(p.parent_path());
        }
        
        std::ofstream out(p, std::ios::binary);
        out.write(blob_data.data(), blob_data.size());
        out.close();
        
        index.add(f.path, f.sha1);
    }
    
    index.write();
    
    if (is_branch) {
        std::ofstream head_file(fs::path(".git") / "HEAD");
        head_file << "ref: refs/heads/" << target << "\n";
    } else {
        std::ofstream head_file(fs::path(".git") / "HEAD");
        head_file << target_sha << "\n";
    }
    
    std::cout << "Switched to " << (is_branch ? "branch '" : "commit '") << target << "'\n";
}

}
}
