#pragma once

#include "../../../inc/link.h"

class c_esp
{
    static ImColor health_color(float health, float max_health);
    void add_part_bounds(u64 part, float hw, float hh, float hd, vec2* points, int& count);
    void add_head_bounds(u64 head, float radius, vec2* points, int& count);

public:
    void render();
};

singleton_feature(esp, c_esp);
