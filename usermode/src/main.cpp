#include <windows.h>
#include "../inc/link.h"

#include <thread>
#include <chrono>
#include <cstdio>

#include "directx/directx.h"
#include "gui/gui.h"
#include "../inc/driver/driver_io.h"
#include "../inc/config/config.h"
#include <filesystem>
#include "cheat/esp/esp.h"
#include "cheat/aimbot/aimbot.h"
#include "cheat/misc/misc.h"


int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    g_console->spawn("roblox external");

    g_console->print(icon_type::CON_STAGE, "waiting for roblox...");

    while (!memory::g_process->connect(L"RobloxPlayerBeta.exe")) {
        if (GetAsyncKeyState(VK_END) & 1) {
            c_ctx::pause();
            return 0;
        }
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }

    system("cls");
    g_console->print(icon_type::CON_OK, "connected. pid: %lu", memory::g_process->get_pid());

    if (!driver::g_driver->open()) {
        g_console->print(icon_type::CON_ERROR, "driver open failed (err=%lu)", GetLastError());
        c_ctx::pause();
        return 1;
    }
    g_console->print(icon_type::CON_OK, "driver connected.");

    u64 roblox_base = memory::g_process->get_module_base(L"RobloxPlayerBeta.exe");
    if (!roblox_base) {
        g_console->print(icon_type::CON_ERROR, "get_module_base failed (err=%lu)", GetLastError());
        c_ctx::pause();
        return 1;
    }
    g_console->print(icon_type::CON_OK, "roblox base: 0x%llx", roblox_base);

    u16 mz = 0;
    if (driver::g_driver->read(memory::g_process->get_pid(), roblox_base, mz) && mz == 0x5A4D) {
        g_console->print(icon_type::CON_OK, "driver read verified (MZ ok)");
    }
    else {
        g_console->print(icon_type::CON_ERROR, "driver read failed (got 0x%04x, err=%lu)", mz, GetLastError());
        c_ctx::pause();
        return 1;
    }

    if (!g_roblox->init(memory::g_process->get_pid(), roblox_base)) {
        g_console->print(icon_type::CON_ERROR, "roblox init failed — continuing anyway");
    }

    if (!directx::create()) {
        g_console->print(icon_type::CON_ERROR, "directx::create failed");
        c_ctx::pause();
        return 1;
    }

    if (std::filesystem::exists(config::get_dir() + "\\default.json")) {
        config::load("default");
        //g_console->print(icon_type::CON_OK, "loaded default config");
    }

    g_console->print(icon_type::CON_OK, "initialized.");

    while (directx::pump()) {
        if (g_vars->keybinds.menu_toggle.toggled())
            ctx->menu_open = !ctx->menu_open;

        if (g_vars->keybinds.exit.toggled())
            break;

        directx::begin_frame();

        HWND fg = GetForegroundWindow();

        // this will work like shit lol
        bool roblox_focused = false;
        if (fg) {
            wchar_t title[64]{};
            GetWindowTextW(fg, title, 64);
            roblox_focused = (wcsstr(title, L"Roblox") != nullptr);
        }

        if (roblox_focused) {
            f::esp.render();
            f::aimbot.render();
            f::aimbot.run();
            f::misc.run();
        }
        if (ctx->menu_open)
            gui::menu->render();

        directx::end_frame();
    }

    directx::destroy();
    driver::g_driver->close();
    memory::g_process->disconnect();
    g_console->kill();
    return 0;
}
