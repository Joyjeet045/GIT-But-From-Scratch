#include "network.h"
#include "../config/repository.h"
#include "../refs/refs.h"
#include "checkout.h"
#include "../../storage/pack.h"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <cstdlib>
#include <algorithm>

namespace fs = std::filesystem;

namespace mygit {
namespace core {

void clone_repo(const std::string& url, const std::string& dir) {
    std::cout << "Cloning into '" << dir << "'...\n";
    
    fs::create_directories(dir);
    auto old_cwd = fs::current_path();
    fs::current_path(dir);
    
    init_repo(".");
    
    std::cout << "Discovering refs...\n";
    std::string refs_cmd = "curl -s -L \"" + url + "/info/refs?service=git-upload-pack\" > refs.bin";
    std::system(refs_cmd.c_str());
    
    std::ifstream refs_file("refs.bin", std::ios::binary);
    std::string head_sha;
    
    if (refs_file) {
        std::string line;
        while (std::getline(refs_file, line)) {
            if (line.find("HEAD") != std::string::npos && line.length() > 44) {
                size_t space = line.find(' ');
                if (space != std::string::npos && space >= 44) {
                    head_sha = line.substr(space - 40, 40);
                    break;
                }
            }
        }
        refs_file.close();
    }
    
    if (head_sha.empty()) {
        fs::current_path(old_cwd);
        throw std::runtime_error("Could not find HEAD ref on remote");
    }
    
    std::cout << "Found remote HEAD: " << head_sha << "\n";
    
    std::ofstream req_file("req.bin", std::ios::binary);
    std::string want_pkt = "0032want " + head_sha + "\n";
    std::string flush_pkt = "0000";
    std::string done_pkt = "0009done\n";
    req_file << want_pkt << flush_pkt << done_pkt;
    req_file.close();
    
    std::cout << "Fetching packfile...\n";
    std::string post_cmd = "curl -s -L -X POST -H \"Content-Type: application/x-git-upload-pack-request\" "
                           "--data-binary @req.bin \"" + url + "/git-upload-pack\" > response.bin";
    std::system(post_cmd.c_str());
    
    std::ifstream resp("response.bin", std::ios::binary | std::ios::ate);
    std::streamsize size = resp.tellg();
    resp.seekg(0, std::ios::beg);
    std::vector<char> resp_data(size);
    resp.read(resp_data.data(), size);
    resp.close();
    
    std::string pack_sig = "PACK";
    auto pack_it = std::search(resp_data.begin(), resp_data.end(), pack_sig.begin(), pack_sig.end());
    if (pack_it == resp_data.end()) {
        fs::current_path(old_cwd);
        throw std::runtime_error("Server did not return a valid packfile");
    }
    
    std::ofstream pack_file(".git/pack.pack", std::ios::binary);
    pack_file.write(&*pack_it, std::distance(pack_it, resp_data.end()));
    pack_file.close();
    
    storage::unpack_packfile(".git/pack.pack");
    
    fs::remove("refs.bin");
    fs::remove("req.bin");
    fs::remove("response.bin");
    fs::remove(".git/pack.pack");
    
    std::cout << "Checking out files...\n";
    
    update_ref("refs/heads/main", head_sha);
    std::ofstream head_file(fs::path(".git") / "HEAD");
    head_file << "ref: refs/heads/main\n";
    head_file.close();

    mygit::core::checkout("main");
    
    fs::current_path(old_cwd);
}

}
}
