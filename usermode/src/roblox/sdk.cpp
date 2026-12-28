#include "../../inc/link.h"

u64 c_roblox::read_ptr(u64 addr) {
    u64 val = 0;
    read(addr, val);
    return val;
}

std::string c_roblox::read_roblox_string(u64 str_ptr) {
    u64 len = 0;
    read(str_ptr + c_offsets::StringLength, len);
    if (len == 0 || len > 256) return "";

    u64 buf_addr = 0;
    if (len <= 15) {
        buf_addr = str_ptr;
    } else {
        read(str_ptr, buf_addr);
        if (!buf_addr) return "";
    }

    std::string result;
    result.resize(len);
    u64 remaining = len;
    u64 offset = 0;
    while (remaining > 0) {
        u32 chunk = (remaining > 120) ? 120 : (u32)remaining;
        if (!driver::g_driver->read(pid, buf_addr + offset, result.data() + offset, chunk))
            return "";
        offset += chunk;
        remaining -= chunk;
    }
    return result;
}

std::string c_roblox::get_name(u64 inst) {
    u64 name_container = read_ptr(inst + c_offsets::Inst_NameContainer);
    if (!name_container) return "";
    return read_roblox_string(name_container + c_offsets::Inst_Name);
}

std::vector<u64> c_roblox::get_children(u64 inst) {
    std::vector<u64> out;

    u64 container = read_ptr(inst + c_offsets::Inst_ChildrenStart);
    if (!container) return out;

    u64 start = read_ptr(container);
    if (!start) return out;

    u64 end = read_ptr(container + c_offsets::Inst_ChildrenEnd);
    if (!end || end <= start) return out;

    constexpr u64 stride = 16;
    u64 count = (end - start) / stride;
    if (count > 2000) count = 2000;

    out.reserve(count);
    for (u64 i = 0; i < count; i++) {
        u64 child = read_ptr(start + i * stride);
        if (child) out.push_back(child);
    }
    return out;
}

u64 c_roblox::find_child(u64 inst, const std::string& name) {
    for (u64 child : get_children(inst)) {
        if (get_name(child) == name)
            return child;
    }
    return 0;
}

u64 c_roblox::get_datamodel() {
    u64 fdm = read_ptr(base + c_offsets::FakeDataModel);
    if (!fdm) return 0;
    return read_ptr(fdm + c_offsets::FDM_RealDataModel);
}

u64 c_roblox::get_local_player() {
    if (!players) return 0;
    return read_ptr(players + c_offsets::Player_LocalPlayer);
}

u64 c_roblox::get_character() {
    u64 lp = local_player ? local_player : get_local_player();
    if (!lp) return 0;
    return read_ptr(lp + c_offsets::Player_ModelInstance);
}

u64 c_roblox::get_humanoid() {
    u64 character = get_character();
    if (!character) return 0;
    return find_child(character, "Humanoid");
}

u64 c_roblox::get_root_part() {
    u64 hum = get_humanoid();
    if (!hum) return 0;
    return read_ptr(hum + c_offsets::Hum_HumanoidRootPart);
}

vec3 c_roblox::get_position(u64 part) {
    vec3 pos{};
    if (!part) return pos;
    u64 prim = read_ptr(part + c_offsets::BP_Primitive);
    if (!prim) return pos;
    read(prim + c_offsets::Prim_Position, pos);
    return pos;
}

float c_roblox::get_health() {
    u64 hum = get_humanoid();
    if (!hum) return 0.f;
    float val = 0.f;
    read(hum + c_offsets::Hum_Health, val);
    return val;
}

float c_roblox::get_max_health() {
    u64 hum = get_humanoid();
    if (!hum) return 0.f;
    float val = 0.f;
    read(hum + c_offsets::Hum_MaxHealth, val);
    return val;
}

float c_roblox::get_walkspeed() {
    u64 hum = get_humanoid();
    if (!hum) return 0.f;
    float val = 0.f;
    read(hum + c_offsets::Hum_Walkspeed, val);
    return val;
}

u64 c_roblox::get_camera() {
    if (!workspace) return 0;
    return read_ptr(workspace + c_offsets::WS_CurrentCamera);
}

bool c_roblox::world_to_screen(const vec3& world, vec2& screen) {
    u64 ve = read_ptr(base + c_offsets::VE_Pointer);
    if (!ve) return false;

    float m[16]{};
    read(ve + c_offsets::VE_ViewMatrix, m);

    float qx = world.x * m[0]  + world.y * m[1]  + world.z * m[2]  + m[3];
    float qy = world.x * m[4]  + world.y * m[5]  + world.z * m[6]  + m[7];
    float qw = world.x * m[12] + world.y * m[13] + world.z * m[14] + m[15];

    if (qw < 0.1f)
        return false;

    float sw = (float)ctx->screen_width;
    float sh = (float)ctx->screen_height;

    float ndc_x = qx / qw;
    float ndc_y = qy / qw;

    screen.x = (sw * 0.5f * ndc_x) + (sw * 0.5f);
    screen.y = -(sh * 0.5f * ndc_y) + (sh * 0.5f);

    return (screen.x >= -100.f && screen.x <= sw + 100.f &&
            screen.y >= -100.f && screen.y <= sh + 100.f);
}

std::string c_roblox::get_server_ip() {
    if (!datamodel) return "";
    return read_roblox_string(datamodel + 0x5d0);
}

bool c_roblox::init(u32 process_id, u64 roblox_base) {
    pid = process_id;
    base = roblox_base;

    datamodel = get_datamodel();
    if (!datamodel) {
        g_console->print(icon_type::CON_ERROR, "failed to resolve DataModel");
        return false;
    }
    g_console->print(icon_type::CON_OK, "DataModel: 0x%llx", datamodel);

    u64 place_id = 0;
    read(datamodel + c_offsets::DM_PlaceId, place_id);
    g_console->print(icon_type::CON_OK, "PlaceId: %llu", place_id);

    players = find_child(datamodel, "Players");
    if (!players) {
        g_console->print(icon_type::CON_ERROR, "Players service not found");
        return false;
    }

    local_player = get_local_player();
    if (!local_player) {
        g_console->print(icon_type::CON_ERROR, "LocalPlayer is null");
        return false;
    }

    display_name = read_roblox_string(local_player + c_offsets::Player_DisplayName);
    read(local_player + c_offsets::Player_UserId, user_id);

    g_console->print(icon_type::CON_OK, "LocalPlayer: %s (id: %lld)", display_name.c_str(), user_id);

    u64 character = get_character();
    if (character) {
        u64 hum = find_child(character, "Humanoid");
        if (hum) {
            g_console->print(icon_type::CON_OK, "  Health: %.1f/%.1f  WalkSpeed: %.1f",
                get_health(), get_max_health(), get_walkspeed());
        }
    }

    workspace = find_child(datamodel, "Workspace");
    if (workspace)
        g_console->print(icon_type::CON_OK, "Workspace: 0x%llx", workspace);

    return true;
}

void c_roblox::apply_movement_settings() {
    if (!humanoid) {
        u64 character = get_character();
        if (character)
            humanoid = find_child(character, "Humanoid");
    }
    if (!humanoid) return;

    if (g_vars->movement.walkspeed_enabled) {
        write(humanoid + c_offsets::Hum_Walkspeed, g_vars->movement.walkspeed);
        write(humanoid + c_offsets::Hum_WalkspeedCheck, g_vars->movement.walkspeed);
        walkspeed_was_active = true;
    } else if (walkspeed_was_active) {
        write(humanoid + c_offsets::Hum_Walkspeed, 16.f);
        write(humanoid + c_offsets::Hum_WalkspeedCheck, 16.f);
        walkspeed_was_active = false;
    }

    if (g_vars->movement.jumppower_enabled) {
        write(humanoid + c_offsets::Hum_JumpPower, g_vars->movement.jumppower);
        jumppower_was_active = true;
    } else if (jumppower_was_active) {
        write(humanoid + c_offsets::Hum_JumpPower, 50.f);
        jumppower_was_active = false;
    }

    if (g_vars->movement.gravity_enabled) {
        u64 world_ptr = read_ptr(workspace + c_offsets::WS_World);
        if (world_ptr)
            write(world_ptr + 0x298, g_vars->movement.gravity);
        gravity_was_active = true;
    } else if (gravity_was_active) {
        u64 world_ptr = read_ptr(workspace + c_offsets::WS_World);
        if (world_ptr)
            write(world_ptr + 0x298, 196.2f);
        gravity_was_active = false;
    }
}
