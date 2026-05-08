/*
    sha1.hpp - Header-only SHA-1 implementation in C++
    Based on public domain implementations.
*/

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace mygit {
namespace util {

class SHA1 {
public:
    SHA1();
    void update(const std::string &s);
    void update(const std::vector<char>& data);
    std::string final();
    static std::string from_file(const std::string &filename);

private:
    uint32_t digest[5];
    std::string buffer;
    uint64_t transforms;

    void reset();
    void transform(uint32_t block[80]);
};

std::string sha1(const std::string &string);
std::string sha1(const std::vector<char> &data);

} 
} 
