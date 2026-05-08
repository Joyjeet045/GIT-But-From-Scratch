#pragma once

#include <string>
#include <vector>

namespace mygit {
namespace core {

struct Commit {
    std::string tree_hash;
    std::vector<std::string> parent_hashes;
    std::string author;
    std::string committer;
    std::string message;
};


std::string commit_tree(const std::string& tree_hash, 
                        const std::vector<std::string>& parents, 
                        const std::string& message);


Commit parse_commit(const std::vector<char>& data);

} 
} 
