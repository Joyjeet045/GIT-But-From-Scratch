#include "disk.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <zlib.h>
#include <iostream>

namespace fs = std::filesystem;

namespace mygit {
namespace storage {

std::vector<char> compress_data(const std::vector<char>& data) {
    z_stream zs;
    zs.zalloc = Z_NULL;
    zs.zfree = Z_NULL;
    zs.opaque = Z_NULL;
    
    
    if (deflateInit(&zs, Z_DEFAULT_COMPRESSION) != Z_OK) {
        throw std::runtime_error("Failed to initialize zlib compression");
    }

    zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
    zs.avail_in = data.size();

    int ret;
    char outbuffer[32768];
    std::vector<char> compressed;

    do {
        zs.next_out = reinterpret_cast<Bytef*>(outbuffer);
        zs.avail_out = sizeof(outbuffer);

        ret = deflate(&zs, Z_FINISH);

        size_t have = sizeof(outbuffer) - zs.avail_out;
        compressed.insert(compressed.end(), outbuffer, outbuffer + have);
    } while (ret != Z_STREAM_END && ret == Z_OK);

    deflateEnd(&zs);

    if (ret != Z_STREAM_END) {
        throw std::runtime_error("Exception during zlib compression");
    }

    return compressed;
}

std::vector<char> decompress_data(const std::vector<char>& compressed_data) {
    z_stream zs;
    zs.zalloc = Z_NULL;
    zs.zfree = Z_NULL;
    zs.opaque = Z_NULL;

    
    if (inflateInit(&zs) != Z_OK) {
        throw std::runtime_error("Failed to initialize zlib decompression");
    }

    zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(compressed_data.data()));
    zs.avail_in = compressed_data.size();

    int ret;
    char outbuffer[32768];
    std::vector<char> decompressed;

    do {
        zs.next_out = reinterpret_cast<Bytef*>(outbuffer);
        zs.avail_out = sizeof(outbuffer);

        ret = inflate(&zs, 0);

        size_t have = sizeof(outbuffer) - zs.avail_out;
        decompressed.insert(decompressed.end(), outbuffer, outbuffer + have);
    } while (ret != Z_STREAM_END && ret == Z_OK);

    inflateEnd(&zs);

    if (ret != Z_STREAM_END) {
        throw std::runtime_error("Exception during zlib decompression");
    }

    return decompressed;
}

void write_object_atomic(const std::string& hash, const std::vector<char>& data) {
    if (hash.length() != 40) {
        throw std::invalid_argument("Invalid hash length");
    }

    std::string dir_name = hash.substr(0, 2);
    std::string file_name = hash.substr(2);

    fs::path object_dir = fs::path(".git") / "objects" / dir_name;
    fs::path final_path = object_dir / file_name;

    
    if (fs::exists(final_path)) {
        return;
    }

    
    fs::create_directories(object_dir);

    
    std::vector<char> compressed_data = compress_data(data);

    
    fs::path temp_path = final_path.string() + ".tmp";
    std::ofstream out(temp_path, std::ios::binary);
    if (!out) {
        throw std::runtime_error("Failed to create temporary object file");
    }
    out.write(compressed_data.data(), compressed_data.size());
    out.close();

    
    fs::rename(temp_path, final_path);
}

std::vector<char> read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        throw std::runtime_error("Failed to open file: " + path);
    }

    std::streamsize size = in.tellg();
    in.seekg(0, std::ios::beg);

    std::vector<char> buffer(size);
    if (in.read(buffer.data(), size)) {
        return buffer;
    }
    throw std::runtime_error("Failed to read file: " + path);
}

std::vector<char> read_object(const std::string& hash) {
    if (hash.length() != 40) {
        throw std::invalid_argument("Invalid hash length");
    }

    std::string dir_name = hash.substr(0, 2);
    std::string file_name = hash.substr(2);

    fs::path object_path = fs::path(".git") / "objects" / dir_name / file_name;

    if (!fs::exists(object_path)) {
        throw std::runtime_error("Object not found: " + hash);
    }

    std::vector<char> compressed_data = read_file(object_path.string());
    return decompress_data(compressed_data);
}

} 
} 
