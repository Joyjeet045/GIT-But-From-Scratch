#pragma once

#include <string>
#include <vector>

namespace mygit {
namespace util {

struct Edit {
    char type; 
    std::string line;
};



std::vector<Edit> compute_diff(const std::vector<std::string>& a, const std::vector<std::string>& b);


std::vector<std::string> split_lines(const std::string& str);

} 
} 
