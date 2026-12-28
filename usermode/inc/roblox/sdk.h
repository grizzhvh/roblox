#pragma once

#include "../typedefs.h"
#include "../memory.h"
#include "../console/console.h"
#include "../../src/driver/driver_io.h"

#include <string>
#include <vector>

class c_roblox
{
public:
    u32  pid = 0;
    u64  base = 0;

    u64  datamodel = 0;
    u64  workspace = 0;
    u64  players = 0;
    u64  local_player = 0;
    u64  humanoid = 0;

    std::string display_name;
    i64  user_id = 0;

    bool init(u32 process_id, u64 roblox_base);

    template <typename T>
    bool read(u64 addr, T& out) {
        return driver::g_driver->read(pid, addr, out);
    }

    template <typename T>
    bool write(u64 addr, const T& in) {
        return driver::g_driver->write(pid, addr, in);
    }

    u64  read_ptr(u64 addr);
    std::string read_roblox_string(u64 str_ptr);

    std::string         get_name(u64 inst);
    std::vector<u64>    get_children(u64 inst);
    u64                 find_child(u64 inst, const std::string& name);

    u64  get_datamodel();
    u64  get_local_player();
    u64  get_character();
    u64  get_humanoid();
    u64  get_root_part();
    u64  get_camera();

    vec3  get_position(u64 part);
    float get_health();
    float get_max_health();
    float get_walkspeed();

    bool world_to_screen(const vec3& world, vec2& screen);
    std::string get_server_ip();

    void apply_movement_settings();

private:
    bool walkspeed_was_active  = false;
    bool jumppower_was_active  = false;
    bool gravity_was_active    = false;
};
