#pragma once
#include <string>
#include <vector>

namespace mygit {
namespace core {

struct ReflogEntry {
    std::string old_sha;
    std::string new_sha;
    std::string action;
    std::string timestamp;
};

void append_reflog(const std::string& ref, const std::string& old_sha,
                   const std::string& new_sha, const std::string& action);
std::vector<ReflogEntry> read_reflog(const std::string& ref);

}
}
