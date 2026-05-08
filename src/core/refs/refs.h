#pragma once

#include <string>

namespace mygit {
namespace core {


std::string read_head();



std::string resolve_ref(const std::string& ref_path);


void update_ref(const std::string& ref_path, const std::string& commit_hash);

} 
} 
