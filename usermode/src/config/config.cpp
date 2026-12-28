#include "config.h"
#include "../../inc/link.h"

#include <nlohmann/json.hpp>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <ShlObj.h>

namespace fs = std::filesystem;
using json = nlohmann::json;

static json serialize_keybind(const keybind& kb) {
    return kb.key;
}

static void deserialize_keybind(const json& j, keybind& kb) {
    kb.key = j.get<int>();
    kb.waiting = false;
}

std::string config::get_dir() {
    char docs[MAX_PATH]{};
    if (FAILED(SHGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, 0, docs)))
        return "";

    std::string dir = std::string(docs) + "\\roblox\\configs";
    fs::create_directories(dir);
    return dir;
}

std::vector<std::string> config::list() {
    std::vector<std::string> names;
    std::error_code ec;
    for (auto& entry : fs::directory_iterator(get_dir(), ec)) {
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".json") continue;
        names.push_back(entry.path().stem().string());
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool config::save(const std::string& name) {
    if (name.empty() || name.size() > 64) return false;

    auto& c = *g_vars;
    json j;

    // this is a little retarded
    j["menu"]["optimized_rendering"] = c.menu.optimized_rendering;

    j["esp"]["enabled"]    = c.esp.players.enabled;
    j["esp"]["name"]       = c.esp.players.name;
    j["esp"]["box"]        = c.esp.players.box;
    j["esp"]["healthbar"]  = c.esp.players.healthbar;
    j["esp"]["distance"]   = c.esp.players.distance;
    j["esp"]["team_check"] = c.esp.players.team_check;

    j["aimbot"]["enabled"]          = c.aimbot.enabled;
    j["aimbot"]["fov"]              = c.aimbot.fov;
    j["aimbot"]["smooth"]           = c.aimbot.smooth;
    j["aimbot"]["draw_fov"]         = c.aimbot.draw_fov;
    j["aimbot"]["team_check"]       = c.aimbot.team_check;
    j["aimbot"]["preserve_target"]  = c.aimbot.preserve_target;
    j["aimbot"]["key"]              = serialize_keybind(c.aimbot.key);

    j["movement"]["walkspeed_enabled"]  = c.movement.walkspeed_enabled;
    j["movement"]["walkspeed"]          = c.movement.walkspeed;
    j["movement"]["jumppower_enabled"]  = c.movement.jumppower_enabled;
    j["movement"]["jumppower"]          = c.movement.jumppower;
    j["movement"]["gravity_enabled"]    = c.movement.gravity_enabled;
    j["movement"]["gravity"]            = c.movement.gravity;

    j["keybinds"]["menu_toggle"] = serialize_keybind(c.keybinds.menu_toggle);
    j["keybinds"]["exit"]        = serialize_keybind(c.keybinds.exit);

    std::string path = get_dir() + "\\" + name + ".json";
    std::string tmp = path + ".tmp";

    std::ofstream f(tmp);

    if (!f.is_open()) 
        return false;

    f << j.dump(4);

    std::error_code ec;
    fs::remove(path, ec);
    fs::rename(tmp, path, ec);
    return !ec;
}

bool config::load(const std::string& name) {
    if (name.empty()) return false;

    std::ifstream f(get_dir() + "\\" + name + ".json");
    if (!f.is_open()) return false;

    json j;
    try { f >> j; }
    catch (...) { return false; }

    auto& c = *g_vars;

    auto get = [&](const char* section, const char* key, auto& dst) {
        try {
            if (j.contains(section) && j[section].contains(key))
                dst = j[section][key].get<std::remove_reference_t<decltype(dst)>>();
        } catch (...) {}
    };

    auto get_kb = [&](const char* section, const char* key, keybind& dst) {
        try {
            if (j.contains(section) && j[section].contains(key))
                deserialize_keybind(j[section][key], dst);
        } catch (...) {}
    };

    get("menu", "optimized_rendering", c.menu.optimized_rendering);

    get("esp", "enabled",    c.esp.players.enabled);
    get("esp", "name",       c.esp.players.name);
    get("esp", "box",        c.esp.players.box);
    get("esp", "healthbar",  c.esp.players.healthbar);
    get("esp", "distance",   c.esp.players.distance);
    get("esp", "team_check", c.esp.players.team_check);

    get("aimbot", "enabled",         c.aimbot.enabled);
    get("aimbot", "fov",             c.aimbot.fov);
    get("aimbot", "smooth",          c.aimbot.smooth);
    get("aimbot", "draw_fov",        c.aimbot.draw_fov);
    get("aimbot", "team_check",      c.aimbot.team_check);
    get("aimbot", "preserve_target", c.aimbot.preserve_target);
    get_kb("aimbot", "key",          c.aimbot.key);

    get("movement", "walkspeed_enabled",  c.movement.walkspeed_enabled);
    get("movement", "walkspeed",          c.movement.walkspeed);
    get("movement", "jumppower_enabled",  c.movement.jumppower_enabled);
    get("movement", "jumppower",          c.movement.jumppower);
    get("movement", "gravity_enabled",    c.movement.gravity_enabled);
    get("movement", "gravity",            c.movement.gravity);

    get_kb("keybinds", "menu_toggle", c.keybinds.menu_toggle);
    get_kb("keybinds", "exit",        c.keybinds.exit);

    return true;
}

bool config::remove(const std::string& name) {
    if (name.empty()) return false;
    std::error_code ec;
    return fs::remove(get_dir() + "\\" + name + ".json", ec);
}
