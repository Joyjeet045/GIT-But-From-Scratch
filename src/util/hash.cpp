#include "hash.h"
#include "sha1.hpp"

namespace mygit {
namespace util {

std::string calculate_sha1(const std::vector<char>& data) {
    return sha1(data);
}

} 
} 

