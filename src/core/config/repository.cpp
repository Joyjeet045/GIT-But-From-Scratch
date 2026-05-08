#include "repository.h"
#include <filesystem>
#include <iostream>
#include <fstream>

namespace fs = std::filesystem;

namespace mygit {
namespace core {

void init_repo(const std::string& path) {
    fs::path repo_path = fs::path(path) / ".git";

    if (fs::exists(repo_path)) {
        std::cout << "Reinitialized existing Git repository in " << fs::absolute(repo_path).string() << "\n";
    } else {
        fs::create_directories(repo_path / "objects");
        fs::create_directories(repo_path / "refs" / "heads");
        fs::create_directories(repo_path / "refs" / "tags");

        
        std::ofstream head_file(repo_path / "HEAD");
        head_file << "ref: refs/heads/main\n";
        head_file.close();

        std::cout << "Initialized empty Git repository in " << fs::absolute(repo_path).string() << "\n";
    }
}

} 
} 
