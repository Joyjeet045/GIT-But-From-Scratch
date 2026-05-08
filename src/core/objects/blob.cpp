#include "blob.h"
#include "../../util/hash.h"
#include "../../storage/disk.h"
#include <string>
#include <vector>
#include <stdexcept>
#include <sstream>
#include <algorithm>

namespace mygit {
namespace core {

std::string hash_object(const std::vector<char>& data, bool write_to_db) {
    
    std::string header = "blob " + std::to_string(data.size()) + '\0';
    
    std::vector<char> store;
    store.reserve(header.size() + data.size());
    store.insert(store.end(), header.begin(), header.end());
    store.insert(store.end(), data.begin(), data.end());

    std::string hash = util::calculate_sha1(store);

    if (write_to_db) {
        storage::write_object_atomic(hash, store);
    }

    return hash;
}

std::vector<char> cat_file(const std::string& hash) {
    std::vector<char> raw_data = storage::read_object(hash);

    
    
    auto null_byte_pos = std::find(raw_data.begin(), raw_data.end(), '\0');
    if (null_byte_pos == raw_data.end()) {
        throw std::runtime_error("Corrupted object: missing null byte in header");
    }

    std::string header(raw_data.begin(), null_byte_pos);
    std::istringstream iss(header);
    std::string type;
    size_t size;

    if (!(iss >> type >> size)) {
        throw std::runtime_error("Corrupted object: invalid header format");
    }

    if (type != "blob") {
        throw std::runtime_error("Object is not a blob");
    }

    
    std::vector<char> content(null_byte_pos + 1, raw_data.end());

    if (content.size() != size) {
        throw std::runtime_error("Corrupted object: size mismatch");
    }

    return content;
}

} 
} 
