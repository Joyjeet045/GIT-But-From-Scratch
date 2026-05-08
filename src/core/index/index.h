#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace mygit {
namespace core {

struct IndexEntry {
    uint32_t ctime_sec = 0;
    uint32_t ctime_nsec = 0;
    uint32_t mtime_sec = 0;
    uint32_t mtime_nsec = 0;
    uint32_t dev = 0;
    uint32_t ino = 0;
    uint32_t mode = 0;
    uint32_t uid = 0;
    uint32_t gid = 0;
    uint32_t size = 0;
    std::string sha1; 
    uint16_t flags = 0;
    std::string path;
};

class Index {
public:
    Index();
    
    
    void read();
    
    
    void write();
    
    
    void add(const std::string& path, const std::string& hex_sha1);
    void remove(const std::string& path);

    void clear() { entries.clear(); }

    const std::vector<IndexEntry>& get_entries() const { return entries; }

private:
    std::vector<IndexEntry> entries;
};

} 
} 
