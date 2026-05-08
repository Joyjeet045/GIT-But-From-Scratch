#include "pack.h"
#include "disk.h"
#include "../util/hash.h"
#include <fstream>
#include <vector>
#include <stdexcept>
#include <iostream>
#include <zlib.h>
#include <filesystem>
#include <cstring>
#include <algorithm>

namespace fs = std::filesystem;

namespace mygit {
namespace storage {

static uint32_t read_u32_pack(std::ifstream& in) {
    char buf[4];
    if (!in.read(buf, 4)) throw std::runtime_error("EOF while reading u32");
    return ((uint32_t)(unsigned char)buf[0] << 24) |
           ((uint32_t)(unsigned char)buf[1] << 16) |
           ((uint32_t)(unsigned char)buf[2] << 8) |
           ((uint32_t)(unsigned char)buf[3]);
}

static std::vector<char> inflate_stream(std::ifstream& in, size_t expected_size) {
    z_stream zs;
    zs.zalloc = Z_NULL;
    zs.zfree = Z_NULL;
    zs.opaque = Z_NULL;
    zs.avail_in = 0;
    zs.next_in = Z_NULL;

    if (inflateInit(&zs) != Z_OK) throw std::runtime_error("inflateInit failed");

    std::vector<char> out;
    out.reserve(expected_size);
    char in_buf[4096];
    char out_buf[4096];
    int ret;

    do {
        if (zs.avail_in == 0) {
            in.read(in_buf, sizeof(in_buf));
            zs.avail_in = in.gcount();
            if (zs.avail_in == 0) break;
            zs.next_in = reinterpret_cast<Bytef*>(in_buf);
        }

        zs.avail_out = sizeof(out_buf);
        zs.next_out = reinterpret_cast<Bytef*>(out_buf);

        ret = inflate(&zs, Z_NO_FLUSH);

        if (ret == Z_NEED_DICT || ret == Z_DATA_ERROR || ret == Z_MEM_ERROR) {
            inflateEnd(&zs);
            throw std::runtime_error("zlib error");
        }

        size_t have = sizeof(out_buf) - zs.avail_out;
        out.insert(out.end(), out_buf, out_buf + have);

    } while (ret != Z_STREAM_END);

    if (zs.avail_in > 0) {
        in.seekg(-(int)zs.avail_in, std::ios_base::cur);
    }

    inflateEnd(&zs);
    return out;
}

static std::vector<char> apply_delta(const std::vector<char>& base_data, const std::vector<char>& delta_data) {
    size_t i = 0;
    
    size_t src_len = 0;
    int shift = 0;
    while (i < delta_data.size()) {
        uint8_t c = delta_data[i++];
        src_len |= (c & 0x7F) << shift;
        shift += 7;
        if (!(c & 0x80)) break;
    }
    
    size_t target_len = 0;
    shift = 0;
    while (i < delta_data.size()) {
        uint8_t c = delta_data[i++];
        target_len |= (c & 0x7F) << shift;
        shift += 7;
        if (!(c & 0x80)) break;
    }

    std::vector<char> target;
    target.reserve(target_len);

    while (i < delta_data.size()) {
        uint8_t cmd = delta_data[i++];
        if (cmd & 0x80) {
            size_t offset = 0;
            size_t size = 0;
            if (cmd & 0x01) offset |= delta_data[i++];
            if (cmd & 0x02) offset |= delta_data[i++] << 8;
            if (cmd & 0x04) offset |= delta_data[i++] << 16;
            if (cmd & 0x08) offset |= delta_data[i++] << 24;
            if (cmd & 0x10) size |= delta_data[i++];
            if (cmd & 0x20) size |= delta_data[i++] << 8;
            if (cmd & 0x40) size |= delta_data[i++] << 16;
            if (size == 0) size = 0x10000;

            target.insert(target.end(), base_data.begin() + offset, base_data.begin() + offset + size);
        } else {
            size_t size = cmd & 0x7F;
            target.insert(target.end(), delta_data.begin() + i, delta_data.begin() + i + size);
            i += size;
        }
    }

    return target;
}

void unpack_packfile(const std::string& pack_file_path) {
    std::ifstream in(pack_file_path, std::ios::binary);
    if (!in) throw std::runtime_error("Could not open packfile");

    char sig[4];
    in.read(sig, 4);
    if (std::memcmp(sig, "PACK", 4) != 0) throw std::runtime_error("Invalid pack signature");

    uint32_t version = read_u32_pack(in);
    if (version != 2 && version != 3) throw std::runtime_error("Unsupported pack version");

    uint32_t num_objects = read_u32_pack(in);
    std::cout << "Unpacking " << num_objects << " objects...\n";

    for (uint32_t obj = 0; obj < num_objects; ++obj) {
        uint8_t c;
        in.read((char*)&c, 1);
        int type = (c >> 4) & 7;
        size_t size = c & 15;
        int shift = 4;
        while (c & 0x80) {
            in.read((char*)&c, 1);
            size |= (c & 0x7F) << shift;
            shift += 7;
        }

        std::string type_str;
        std::string base_hash;

        if (type == 1) type_str = "commit";
        else if (type == 2) type_str = "tree";
        else if (type == 3) type_str = "blob";
        else if (type == 4) type_str = "tag";
        else if (type == 7) {
            char hash_buf[20];
            in.read(hash_buf, 20);
            const char* hex_chars = "0123456789abcdef";
            for (int i=0; i<20; ++i) {
                base_hash.push_back(hex_chars[(hash_buf[i] >> 4) & 0xF]);
                base_hash.push_back(hex_chars[hash_buf[i] & 0xF]);
            }
        } else {
            throw std::runtime_error("Unsupported object type in pack: " + std::to_string(type));
        }

        std::vector<char> inflated = inflate_stream(in, size);

        if (type == 7) {
            std::vector<char> base_obj = read_object(base_hash);
            auto null_pos = std::find(base_obj.begin(), base_obj.end(), '\0');
            std::string base_type(base_obj.begin(), std::find(base_obj.begin(), base_obj.end(), ' '));
            std::vector<char> base_payload(null_pos + 1, base_obj.end());

            std::vector<char> resolved = apply_delta(base_payload, inflated);

            std::string header = base_type + " " + std::to_string(resolved.size()) + '\0';
            std::vector<char> store;
            store.insert(store.end(), header.begin(), header.end());
            store.insert(store.end(), resolved.begin(), resolved.end());
            std::string hash = util::calculate_sha1(store);
            write_object_atomic(hash, store);
        } else {
            std::string header = type_str + " " + std::to_string(inflated.size()) + '\0';
            std::vector<char> store;
            store.insert(store.end(), header.begin(), header.end());
            store.insert(store.end(), inflated.begin(), inflated.end());
            std::string hash = util::calculate_sha1(store);
            write_object_atomic(hash, store);
        }
    }
}

}
}
