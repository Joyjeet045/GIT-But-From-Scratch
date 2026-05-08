#pragma once
#include <string>

namespace mygit {
namespace core {

bool is_ancestor(const std::string& ancestor, const std::string& descendant);
std::string find_merge_base(const std::string& sha1, const std::string& sha2);
void merge(const std::string& target);

}
}
