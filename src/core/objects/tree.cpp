#include "tree.h"
#include "blob.h"
#include "../config/ignore.h"
#include "../../util/hash.h"
#include "../../storage/disk.h"
#include <filesystem>
#include <algorithm>
#include <iostream>
#include <iomanip>

namespace fs = std::filesystem;

namespace mygit {
namespace core {


std::string hex_to_bin(const std::string& hex) {
    std::string bin;
    bin.reserve(20);
    for (size_t i = 0; i < hex.length(); i += 2) {
        std::string byteString = hex.substr(i, 2);
        char byte = (char)strtol(byteString.c_str(), NULL, 16);
        bin.push_back(byte);
    }
    return bin;
}


std::string bin_to_hex(const std::string& bin) {
    std::string hex;
    hex.reserve(40);
    const char* hex_chars = "0123456789abcdef";
    for (unsigned char c : bin) {
        hex.push_back(hex_chars[c >> 4]);
        hex.push_back(hex_chars[c & 15]);
    }
    return hex;
}

std::vector<TreeEntry> parse_tree(const std::vector<char>& data) {
    std::vector<TreeEntry> entries;
    size_t i = 0;
    while (i < data.size()) {
        size_t space_pos = i;
        while (space_pos < data.size() && data[space_pos] != ' ') space_pos++;
        std::string mode(data.begin() + i, data.begin() + space_pos);
        
        i = space_pos + 1;
        size_t null_pos = i;
        while (null_pos < data.size() && data[null_pos] != '\0') null_pos++;
        std::string name(data.begin() + i, data.begin() + null_pos);
        
        i = null_pos + 1;
        std::string bin_sha1(data.begin() + i, data.begin() + i + 20);
        i += 20;

        entries.push_back({mode, name, bin_to_hex(bin_sha1)});
    }
    return entries;
}

std::string write_tree(const std::string& path) {
    std::vector<TreeEntry> entries;

    for (const auto& entry : fs::directory_iterator(path)) {
        if (is_ignored(entry.path().string())) continue;
        std::string name = entry.path().filename().string();

        if (entry.is_directory()) {
            std::string sha1 = write_tree(entry.path().string());
            entries.push_back({"40000", name, sha1});
        } else if (entry.is_regular_file()) {
            std::vector<char> data = storage::read_file(entry.path().string());
            std::string sha1 = hash_object(data, true);
            
            
            
            std::string mode = "100644"; 
            entries.push_back({mode, name, sha1});
        }
    }

    
    std::sort(entries.begin(), entries.end(), [](const TreeEntry& a, const TreeEntry& b) {
        return a.name < b.name;
    });

    std::vector<char> tree_content;
    for (const auto& e : entries) {
        tree_content.insert(tree_content.end(), e.mode.begin(), e.mode.end());
        tree_content.push_back(' ');
        tree_content.insert(tree_content.end(), e.name.begin(), e.name.end());
        tree_content.push_back('\0');
        
        std::string bin_sha1 = hex_to_bin(e.sha1);
        tree_content.insert(tree_content.end(), bin_sha1.begin(), bin_sha1.end());
    }

    std::string header = "tree " + std::to_string(tree_content.size()) + '\0';
    std::vector<char> store;
    store.insert(store.end(), header.begin(), header.end());
    store.insert(store.end(), tree_content.begin(), tree_content.end());

    std::string hash = util::calculate_sha1(store);
    storage::write_object_atomic(hash, store);

    return hash;
}

std::vector<TreeFileData> get_tree_files(const std::string& tree_sha, const std::string& base_path) {
    std::vector<TreeFileData> result;
    
    std::vector<char> raw_data = storage::read_object(tree_sha);
    auto null_pos = std::find(raw_data.begin(), raw_data.end(), '\0');
    if (null_pos != raw_data.end()) {
        raw_data.erase(raw_data.begin(), null_pos + 1);
    }

    std::vector<TreeEntry> entries = parse_tree(raw_data);
    
    for (const auto& entry : entries) {
        std::string full_path = base_path.empty() ? entry.name : base_path + "/" + entry.name;
        
        if (entry.mode == "40000") {
            
            std::vector<TreeFileData> sub_files = get_tree_files(entry.sha1, full_path);
            result.insert(result.end(), sub_files.begin(), sub_files.end());
        } else {
            
            result.push_back({full_path, entry.sha1, entry.mode});
        }
    }
    
    return result;
}

} 
} 
