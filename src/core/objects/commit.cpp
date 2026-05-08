#include "commit.h"
#include "../config/config.h"
#include "../../util/hash.h"
#include "../../storage/disk.h"
#include <sstream>
#include <chrono>
#include <iostream>

namespace mygit {
namespace core {

std::string get_timestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t time = std::chrono::system_clock::to_time_t(now);
    
    return std::to_string(time) + " +0000";
}

std::string commit_tree(const std::string& tree_hash, 
                        const std::vector<std::string>& parents, 
                        const std::string& message) {
    std::stringstream ss;
    ss << "tree " << tree_hash << "\n";
    for (const auto& p : parents) {
        ss << "parent " << p << "\n";
    }
    
    std::string name = get_config("user.name");
    std::string email = get_config("user.email");
    if (name.empty()) name = "MyGit User";
    if (email.empty()) email = "user@example.com";

    std::string author = name + " <" + email + "> " + get_timestamp();
    ss << "author " << author << "\n";
    ss << "committer " << author << "\n";
    ss << "\n" << message << "\n";

    std::string content = ss.str();
    std::string header = "commit " + std::to_string(content.size()) + '\0';
    
    std::vector<char> store;
    store.insert(store.end(), header.begin(), header.end());
    store.insert(store.end(), content.begin(), content.end());

    std::string hash = util::calculate_sha1(store);
    storage::write_object_atomic(hash, store);

    return hash;
}

Commit parse_commit(const std::vector<char>& data) {
    Commit c;
    std::string content(data.begin(), data.end());
    std::istringstream iss(content);
    std::string line;
    
    while (std::getline(iss, line) && !line.empty()) {
        if (line.rfind("tree ", 0) == 0) {
            c.tree_hash = line.substr(5);
        } else if (line.rfind("parent ", 0) == 0) {
            c.parent_hashes.push_back(line.substr(7));
        } else if (line.rfind("author ", 0) == 0) {
            c.author = line.substr(7);
        } else if (line.rfind("committer ", 0) == 0) {
            c.committer = line.substr(10);
        }
    }
    
    
    std::stringstream msg;
    while (std::getline(iss, line)) {
        msg << line << "\n";
    }
    c.message = msg.str();
    
    if (!c.message.empty() && c.message.back() == '\n') c.message.pop_back();

    return c;
}

} 
} 
