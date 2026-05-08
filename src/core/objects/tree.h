#pragma once

#include <string>
#include <vector>

namespace mygit {
namespace core {

struct TreeEntry {
    std::string mode;
    std::string name;
    std::string sha1; 
};


std::vector<TreeEntry> parse_tree(const std::vector<char>& data);




std::string write_tree(const std::string& path = ".");

struct TreeFileData {
    std::string path;
    std::string sha1;
    std::string mode;
};


std::vector<TreeFileData> get_tree_files(const std::string& tree_sha, const std::string& base_path = "");

} 
} 
