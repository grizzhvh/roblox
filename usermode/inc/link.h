#pragma once

#include "memory.h"
#include "console/console.h"
#include "drawsystem/drawsystem.h"
#include "roblox/sdk.h"

class c_ctx
{
public:
    std::atomic_int cursor_status = ATOMIC_VAR_INIT(2);

    bool menu_open = false;
    int screen_width = 0;
    int screen_height = 0;

    bool get_render_state();
    void set_render_state(bool state);

private:
    bool do_optimized_render = false;
};

class c_offsets
{
public:
    static constexpr uptr TaskScheduler        = 0x939d898;
    static constexpr uptr FakeDataModel        = 0x940e190;

    static constexpr uptr TS_JobStart           = 0xc8;
    static constexpr uptr TS_JobEnd             = 0xd0;
    static constexpr uptr TS_JobName            = 0x18;
    static constexpr uptr TS_MaxFPS             = 0xb0;

    static constexpr uptr RJ_FakeDataModel      = 0x38;
    static constexpr uptr RJ_RealDataModel      = 0x1f0;

    static constexpr uptr FDM_RealDataModel     = 0x1f8;

    static constexpr uptr DM_PlaceId            = 0x1a8;
    static constexpr uptr DM_GameId             = 0x1a0;
    static constexpr uptr DM_CreatorId          = 0x198;
    static constexpr uptr DM_Workspace          = 0x168;
    static constexpr uptr DM_ScriptContext       = 0x450;

    static constexpr uptr Inst_Parent           = 0x60;
    static constexpr uptr Inst_ChildrenStart    = 0x70;
    static constexpr uptr Inst_ChildrenEnd      = 0x8;
    static constexpr uptr Inst_NameContainer    = 0x68;
    static constexpr uptr Inst_Name             = 0x0;
    static constexpr uptr Inst_ClassBase        = 0x1b8;
    static constexpr uptr Inst_ClassDescriptor  = 0x18;
    static constexpr uptr Inst_ClassName        = 0x8;

    static constexpr uptr Player_LocalPlayer    = 0x118;
    static constexpr uptr Player_DisplayName    = 0x120;
    static constexpr uptr Player_UserId         = 0xb8;
    static constexpr uptr Player_ModelInstance  = 0x2d0;
    static constexpr uptr Player_Team           = 0x310;
    static constexpr uptr Player_AccountAge     = 0x394;

    static constexpr uptr Hum_Health            = 0x184;
    static constexpr uptr Hum_MaxHealth         = 0x1a0;
    static constexpr uptr Hum_Walkspeed         = 0x1c8;
    static constexpr uptr Hum_JumpPower         = 0x19c;
    static constexpr uptr Hum_JumpHeight        = 0x198;
    static constexpr uptr Hum_HumanoidRootPart  = 0x460;
    static constexpr uptr Hum_MoveDirection     = 0x134;
    static constexpr uptr Hum_WalkspeedCheck    = 0x39c;

    static constexpr uptr BP_Primitive          = 0x178;
    static constexpr uptr BP_Transparency       = 0x118;
    static constexpr uptr BP_Color3             = 0x11c;
    static constexpr uptr BP_CastShadow         = 0x120;

    static constexpr uptr Prim_Position         = 0xd4;
    static constexpr uptr Prim_Rotation         = 0xb0;
    static constexpr uptr Prim_Size             = 0x1c4;
    static constexpr uptr Prim_LinVelocity      = 0xe0;
    static constexpr uptr Prim_AngVelocity      = 0xec;

    static constexpr uptr Cam_CameraSubject     = 0xb0;
    static constexpr uptr Cam_Rotation          = 0xc0;
    static constexpr uptr Cam_Position          = 0xe4;
    static constexpr uptr Cam_FOV               = 0x128;

    static constexpr uptr WS_CurrentCamera      = 0x4d0;
    static constexpr uptr WS_DistributedGameTime= 0x4f0;
    static constexpr uptr WS_World              = 0x430;

    static constexpr uptr VE_Pointer            = 0x8e87778;
    static constexpr uptr VE_ViewMatrix         = 0x1b0;

    static constexpr uptr Misc_Value            = 0xa0;
    static constexpr uptr StringLength          = 0x10;
};

struct keybind {
    int key = 0;
    bool waiting = false;

    bool held() const { return key && (GetAsyncKeyState(key) & 0x8000); }
    bool toggled() const { return key && (GetAsyncKeyState(key) & 1); }

    const char* name() const {
        if (!key) return "none";
        switch (key) {
            case VK_LBUTTON:  return "mouse1";
            case VK_RBUTTON:  return "mouse2";
            case VK_MBUTTON:  return "mouse3";
            case VK_XBUTTON1: return "mouse4";
            case VK_XBUTTON2: return "mouse5";
        }
        static char buf[32];
        UINT scan = MapVirtualKeyA(key, MAPVK_VK_TO_VSC);
        if (scan && GetKeyNameTextA(scan << 16, buf, sizeof(buf)))
            return buf;
        sprintf_s(buf, "0x%02X", key);
        return buf;
    }
};

class c_config {
public:
    struct {
        bool optimized_rendering = false;
    } menu;

    struct {
        struct {
            bool enabled   = true;
            bool name      = true;
            bool box       = true;
            bool healthbar = true;
            bool distance  = true;
            bool team_check = true;
        } players;
    } esp;

    struct {
        bool enabled        = false;
        float fov           = 120.f;
        float smooth        = 5.f;
        bool draw_fov       = true;
        bool team_check     = true;
        bool preserve_target = true;
        keybind key         = { VK_RBUTTON };
    } aimbot;

    struct {
        bool walkspeed_enabled  = false;
        float walkspeed         = 16.f;
        bool jumppower_enabled  = false;
        float jumppower         = 50.f;
        bool gravity_enabled    = false;
        float gravity           = 196.2f;
    } movement;

    struct {
        keybind menu_toggle   = { VK_INSERT };
        keybind exit          = { VK_END };
    } keybinds;
};

singleton(ctx, c_ctx);
singleton(g_offsets, c_offsets);
singleton(g_vars, c_config);
singleton(g_console, c_console);
singleton(g_draw_add, c_render);
singleton(drawsystem, c_drawsystem);
singleton(g_draw, c_render_threaded);

singleton(g_roblox, c_roblox);
