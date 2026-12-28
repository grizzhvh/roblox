#pragma once

#include "../../../inc/link.h"

class c_misc
{
    bool walkspeed_was_active = false;
    bool jumppower_was_active = false;
    bool gravity_was_active = false;

    u64 get_humanoid();
    void apply_walkspeed(u64 humanoid);
    void apply_jumppower(u64 humanoid);
    void apply_gravity();

public:
    void run();
};

singleton_feature(misc, c_misc);
