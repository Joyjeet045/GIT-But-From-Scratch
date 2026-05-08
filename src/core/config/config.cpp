#include "config.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;

namespace mygit {
namespace core {

std::string get_config(const std::string& key) {
    fs::path config_path = fs::path(".git") / "config";
    if (!fs::exists(config_path)) return "";

    std::ifstream in(config_path);
    std::string line;
    std::string current_section;

    auto split_key = [](const std::string& k, std::string& section, std::string& name) {
        size_t dot = k.find('.');
        if (dot != std::string::npos) {
            section = k.substr(0, dot);
            name = k.substr(dot + 1);
        }
    };

    std::string target_section, target_name;
    split_key(key, target_section, target_name);

    while (std::getline(in, line)) {
        if (line.empty()) continue;
        if (line[0] == '[') {
            size_t end = line.find(']');
            if (end != std::string::npos) {
                current_section = line.substr(1, end - 1);
            }
        } else if (current_section == target_section) {
            size_t eq = line.find('=');
            if (eq != std::string::npos) {
                std::string name = line.substr(0, eq);
                std::string val = line.substr(eq + 1);
                
                name.erase(0, name.find_first_not_of(" \t"));
                name.erase(name.find_last_not_of(" \t") + 1);
                val.erase(0, val.find_first_not_of(" \t"));
                val.erase(val.find_last_not_of(" \t") + 1);

                if (name == target_name) return val;
            }
        }
    }
    return "";
}

void set_config(const std::string& key, const std::string& value) {
    fs::path config_path = fs::path(".git") / "config";
    
    std::string target_section, target_name;
    size_t dot = key.find('.');
    if (dot != std::string::npos) {
        target_section = key.substr(0, dot);
        target_name = key.substr(dot + 1);
    } else {
        return;
    }

    std::vector<std::string> lines;
    if (fs::exists(config_path)) {
        std::ifstream in(config_path);
        std::string line;
        while (std::getline(in, line)) {
            lines.push_back(line);
        }
    }

    bool section_found = false;
    bool key_found = false;
    std::string current_section;

    for (size_t i = 0; i < lines.size(); ++i) {
        std::string line = lines[i];
        if (line.empty()) continue;
        
        if (line[0] == '[') {
            size_t end = line.find(']');
            if (end != std::string::npos) {
                current_section = line.substr(1, end - 1);
                if (current_section == target_section) section_found = true;
            }
        } else if (current_section == target_section) {
            size_t eq = line.find('=');
            if (eq != std::string::npos) {
                std::string name = line.substr(0, eq);
                name.erase(0, name.find_first_not_of(" \t"));
                name.erase(name.find_last_not_of(" \t") + 1);
                
                if (name == target_name) {
                    lines[i] = "\t" + target_name + " = " + value;
                    key_found = true;
                    break;
                }
            }
        }
    }

    if (!key_found) {
        if (!section_found) {
            lines.push_back("[" + target_section + "]");
        }
        lines.push_back("\t" + target_name + " = " + value);
    }

    std::ofstream out(config_path);
    for (const auto& l : lines) {
        out << l << "\n";
    }
}

}
}
