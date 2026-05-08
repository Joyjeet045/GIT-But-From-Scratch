#include "ignore.h"
#include <fstream>
#include <filesystem>
#include <vector>
#include <algorithm>

namespace fs = std::filesystem;

namespace mygit {
namespace core {

bool is_ignored(const std::string& path) {
    if (path.find(".git") != std::string::npos) return true;
    if (path.find("build") != std::string::npos) return true;

    fs::path ignore_path = ".gitignore";
    if (!fs::exists(ignore_path)) return false;

    std::ifstream in(ignore_path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        
        if (path.find(line) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}
}
