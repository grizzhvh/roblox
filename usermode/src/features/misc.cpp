#include "misc.h"

u64 c_misc::get_humanoid() {
    u64 character = g_roblox->get_character();
    if (!character) return 0;
    return g_roblox->find_child(character, "Humanoid");
}

void c_misc::apply_walkspeed(u64 humanoid) {
    if (g_vars->movement.walkspeed_enabled) {
        g_roblox->write(humanoid + c_offsets::Hum_Walkspeed, g_vars->movement.walkspeed);
        g_roblox->write(humanoid + c_offsets::Hum_WalkspeedCheck, g_vars->movement.walkspeed);
        walkspeed_was_active = true;
    } else if (walkspeed_was_active) {
        g_roblox->write(humanoid + c_offsets::Hum_Walkspeed, 16.f);
        g_roblox->write(humanoid + c_offsets::Hum_WalkspeedCheck, 16.f);
        walkspeed_was_active = false;
    }
}

void c_misc::apply_jumppower(u64 humanoid) {
    if (g_vars->movement.jumppower_enabled) {
        g_roblox->write(humanoid + c_offsets::Hum_JumpPower, g_vars->movement.jumppower);
        jumppower_was_active = true;
    } else if (jumppower_was_active) {
        g_roblox->write(humanoid + c_offsets::Hum_JumpPower, 50.f);
        jumppower_was_active = false;
    }
}

void c_misc::apply_gravity() {
    if (g_vars->movement.gravity_enabled) {
        u64 world_ptr = g_roblox->read_ptr(g_roblox->workspace + c_offsets::WS_World);
        if (world_ptr)
            g_roblox->write(world_ptr + 0x298, g_vars->movement.gravity);
        gravity_was_active = true;
    } else if (gravity_was_active) {
        u64 world_ptr = g_roblox->read_ptr(g_roblox->workspace + c_offsets::WS_World);
        if (world_ptr)
            g_roblox->write(world_ptr + 0x298, 196.2f);
        gravity_was_active = false;
    }
}

void c_misc::run() {
    u64 humanoid = get_humanoid();
    if (humanoid) {
        apply_walkspeed(humanoid);
        apply_jumppower(humanoid);
    }
    apply_gravity();
}
