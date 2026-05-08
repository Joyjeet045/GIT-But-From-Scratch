#include "reflog.h"
#include "../config/config.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <ctime>

namespace fs = std::filesystem;

namespace mygit {
namespace core {

void append_reflog(const std::string& ref, const std::string& old_sha,
                   const std::string& new_sha, const std::string& action) {
    std::string safe_ref = ref;
    if (safe_ref == "HEAD") {
        safe_ref = "HEAD";
    }
    
    fs::path log_path = fs::path(".git") / "logs" / safe_ref;
    fs::create_directories(log_path.parent_path());

    std::string name = get_config("user.name");
    std::string email = get_config("user.email");
    if (name.empty()) name = "mygit";
    if (email.empty()) email = "mygit@local";

    std::time_t now = std::time(nullptr);
    std::string timestamp = std::to_string(now) + " +0000";

    std::string old_h = old_sha.empty() ? std::string(40, '0') : old_sha;

    std::ofstream out(log_path, std::ios::app);
    out << old_h << " " << new_sha << " " << name << " <" << email << "> "
        << timestamp << "\t" << action << "\n";
}

std::vector<ReflogEntry> read_reflog(const std::string& ref) {
    std::vector<ReflogEntry> entries;
    fs::path log_path = fs::path(".git") / "logs" / ref;
    
    if (!fs::exists(log_path)) return entries;

    std::ifstream in(log_path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.size() < 82) continue;
        
        ReflogEntry e;
        e.old_sha = line.substr(0, 40);
        e.new_sha = line.substr(41, 40);

        size_t tab_pos = line.find('\t');
        if (tab_pos != std::string::npos) {
            e.action = line.substr(tab_pos + 1);
            std::string mid = line.substr(82, tab_pos - 82);
            size_t last_space = mid.rfind(' ');
            if (last_space != std::string::npos) {
                e.timestamp = mid.substr(last_space + 1);
            }
        }
        entries.push_back(e);
    }
    return entries;
}

}
}
