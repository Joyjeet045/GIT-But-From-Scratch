#pragma once
#include <string>

namespace mygit {
namespace core {

std::string get_config(const std::string& key);
void set_config(const std::string& key, const std::string& value);

}
}
