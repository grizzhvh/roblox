#include "link.h"

bool c_ctx::get_render_state()
{
	return g_vars->menu.optimized_rendering;
}

void c_ctx::pause() {
    std::printf("\npress any key to exit...");
    std::getchar();
}