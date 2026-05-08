#pragma once

#include <vector>
#include <string>

namespace mygit {
namespace storage {



void write_object_atomic(const std::string& hash, const std::vector<char>& data);



std::vector<char> read_object(const std::string& hash);


std::vector<char> read_file(const std::string& path);

} 
} 
