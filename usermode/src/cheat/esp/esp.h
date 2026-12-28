#pragma once

#include "../../../inc/link.h"

class c_esp
{
    static ImColor health_color(float health, float max_health);

public:
    void render();
};

singleton_feature(esp, c_esp);
