#pragma once

#include "../../inc/link.h"

class c_aimbot
{
    inline static u64 locked_player = 0;

    vec2 get_cursor();
    bool is_valid_target(u64 player, u64 local_team);
    vec2 get_head_screen(u64 player);
    vec2 get_target(const vec2& cursor);

public:
    void render();
    void run();
};

singleton_feature(aimbot, c_aimbot);
