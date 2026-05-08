#include "index.h"
#include "../../util/sha1.hpp"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <algorithm>
#include <cstring>
#include <sys/stat.h>

namespace fs = std::filesystem;

namespace mygit {
namespace core {


static std::string hex_to_bin_idx(const std::string& hex) {
    std::string bin;
    bin.reserve(20);
    for (size_t i = 0; i < hex.length(); i += 2) {
        std::string byteString = hex.substr(i, 2);
        char byte = (char)strtol(byteString.c_str(), NULL, 16);
        bin.push_back(byte);
    }
    return bin;
}

static void write_u32(std::vector<char>& buf, uint32_t val) {
    buf.push_back((val >> 24) & 0xFF);
    buf.push_back((val >> 16) & 0xFF);
    buf.push_back((val >> 8) & 0xFF);
    buf.push_back(val & 0xFF);
}

static void write_u16(std::vector<char>& buf, uint16_t val) {
    buf.push_back((val >> 8) & 0xFF);
    buf.push_back(val & 0xFF);
}

static uint32_t read_u32(const char* data) {
    return ((uint32_t)(unsigned char)data[0] << 24) |
           ((uint32_t)(unsigned char)data[1] << 16) |
           ((uint32_t)(unsigned char)data[2] << 8) |
           ((uint32_t)(unsigned char)data[3]);
}

static uint16_t read_u16(const char* data) {
    return ((uint16_t)(unsigned char)data[0] << 8) |
           ((uint16_t)(unsigned char)data[1]);
}

Index::Index() {}

void Index::read() {
    entries.clear();
    fs::path index_path = fs::path(".git") / "index";
    if (!fs::exists(index_path)) return;

    std::ifstream in(index_path, std::ios::binary | std::ios::ate);
    if (!in) throw std::runtime_error("Failed to open index");

    std::streamsize size = in.tellg();
    in.seekg(0, std::ios::beg);
    std::vector<char> data(size);
    if (!in.read(data.data(), size)) throw std::runtime_error("Failed to read index");

    if (size < 12) return; 

    if (std::memcmp(data.data(), "DIRC", 4) != 0) throw std::runtime_error("Invalid index signature");

    uint32_t version = read_u32(data.data() + 4);
    if (version != 2) throw std::runtime_error("Unsupported index version");

    uint32_t count = read_u32(data.data() + 8);
    size_t offset = 12;

    for (uint32_t i = 0; i < count; ++i) {
        IndexEntry entry;
        entry.ctime_sec = read_u32(data.data() + offset); offset += 4;
        entry.ctime_nsec = read_u32(data.data() + offset); offset += 4;
        entry.mtime_sec = read_u32(data.data() + offset); offset += 4;
        entry.mtime_nsec = read_u32(data.data() + offset); offset += 4;
        entry.dev = read_u32(data.data() + offset); offset += 4;
        entry.ino = read_u32(data.data() + offset); offset += 4;
        entry.mode = read_u32(data.data() + offset); offset += 4;
        entry.uid = read_u32(data.data() + offset); offset += 4;
        entry.gid = read_u32(data.data() + offset); offset += 4;
        entry.size = read_u32(data.data() + offset); offset += 4;

        entry.sha1 = std::string(data.data() + offset, 20); offset += 20;
        entry.flags = read_u16(data.data() + offset); offset += 2;

        uint16_t path_len = entry.flags & 0x0FFF;
        entry.path = std::string(data.data() + offset); 
        offset += entry.path.size() + 1; 

        
        size_t entry_size = 62 + entry.path.size() + 1;
        size_t padding = (8 - (entry_size % 8)) % 8;
        if (padding == 0) padding = 8; 
        
        
        
        
        while (offset < data.size() - 20 && data[offset] == '\0') {
            offset++;
        }
        
        entries.push_back(entry);
    }
}

void Index::write() {
    std::sort(entries.begin(), entries.end(), [](const IndexEntry& a, const IndexEntry& b) {
        return a.path < b.path;
    });

    std::vector<char> buf;
    
    
    buf.insert(buf.end(), {'D', 'I', 'R', 'C'});
    write_u32(buf, 2); 
    write_u32(buf, entries.size());

    
    for (const auto& entry : entries) {
        size_t entry_start = buf.size();
        
        write_u32(buf, entry.ctime_sec);
        write_u32(buf, entry.ctime_nsec);
        write_u32(buf, entry.mtime_sec);
        write_u32(buf, entry.mtime_nsec);
        write_u32(buf, entry.dev);
        write_u32(buf, entry.ino);
        write_u32(buf, entry.mode);
        write_u32(buf, entry.uid);
        write_u32(buf, entry.gid);
        write_u32(buf, entry.size);
        
        buf.insert(buf.end(), entry.sha1.begin(), entry.sha1.end());
        write_u16(buf, entry.flags);
        
        buf.insert(buf.end(), entry.path.begin(), entry.path.end());
        buf.push_back('\0');

        size_t entry_size = 62 + entry.path.size() + 1;
        size_t padding = (8 - (entry_size % 8)) % 8;
        if (padding == 0) padding = 8;
        
        for (size_t p = 1; p < padding; ++p) {
            buf.push_back('\0');
        }
    }

    
    std::string checksum = util::sha1(buf);
    std::string bin_checksum = hex_to_bin_idx(checksum);
    buf.insert(buf.end(), bin_checksum.begin(), bin_checksum.end());

    fs::path index_path = fs::path(".git") / "index";
    std::ofstream out(index_path, std::ios::binary);
    if (!out) throw std::runtime_error("Failed to write index");
    out.write(buf.data(), buf.size());
}

void Index::add(const std::string& path, const std::string& hex_sha1) {
    
    struct stat st;
    if (stat(path.c_str(), &st) != 0) {
        throw std::runtime_error("Cannot stat file: " + path);
    }

    
    auto it = std::find_if(entries.begin(), entries.end(), [&](const IndexEntry& e) {
        return e.path == path;
    });

    IndexEntry e;
    e.ctime_sec = st.st_ctime;
    e.mtime_sec = st.st_mtime;
    e.dev = st.st_dev;
    e.ino = st.st_ino;
    e.size = st.st_size;
    e.uid = st.st_uid;
    e.gid = st.st_gid;
    
    
    e.mode = 0x81A4; 

    e.sha1 = hex_to_bin_idx(hex_sha1);
    e.path = path;
    std::replace(e.path.begin(), e.path.end(), '\\', '/'); 

    uint16_t len = e.path.size();
    if (len > 0xFFF) len = 0xFFF;
    e.flags = len;

    if (it != entries.end()) {
        *it = e;
    } else {
        entries.push_back(e);
    }
}

void Index::remove(const std::string& path) {
    std::string norm_path = path;
    std::replace(norm_path.begin(), norm_path.end(), '\\', '/');
    
    entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const IndexEntry& e) {
        return e.path == norm_path;
    }), entries.end());
}

} 
} 
