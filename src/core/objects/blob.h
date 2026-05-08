#pragma once

#include <string>
#include <vector>

namespace mygit {
namespace core {



std::string hash_object(const std::vector<char>& data, bool write_to_db);


std::vector<char> cat_file(const std::string& hash);

} 
} 
