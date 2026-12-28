#pragma once

#include <string>
#include <vector>

namespace config {
    std::string get_dir();
    std::vector<std::string> list();
    bool save(const std::string& name);
    bool load(const std::string& name);
    bool remove(const std::string& name);
}
