#include "refs.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

namespace mygit {
namespace core {

std::string read_head() {
    fs::path head_path = fs::path(".git") / "HEAD";
    if (!fs::exists(head_path)) {
        return "";
    }
    
    std::ifstream in(head_path);
    std::string content;
    std::getline(in, content);
    
    
    if (content.rfind("ref: ", 0) == 0) {
        return content.substr(5);
    }
    return content; 
}

std::string resolve_ref(const std::string& ref_path) {
    fs::path full_path = fs::path(".git") / ref_path;
    if (!fs::exists(full_path)) {
        return "";
    }
    
    std::ifstream in(full_path);
    std::string sha1;
    std::getline(in, sha1);
    return sha1;
}

void update_ref(const std::string& ref_path, const std::string& commit_hash) {
    fs::path full_path = fs::path(".git") / ref_path;
    fs::create_directories(full_path.parent_path());
    
    fs::path temp_path = full_path.string() + ".lock";
    std::ofstream out(temp_path);
    if (!out) {
        throw std::runtime_error("Failed to acquire lock for ref: " + ref_path);
    }
    out << commit_hash << "\n";
    out.close();
    
    fs::rename(temp_path, full_path);
}

} 
} 
