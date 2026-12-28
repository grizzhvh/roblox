#include "aimbot.h"
#include <imgui/imgui.h>
#include <cmath>

vec2 c_aimbot::get_cursor() {
    POINT p;
    GetCursorPos(&p);
    return { (float)p.x, (float)p.y };
}

bool c_aimbot::is_valid_target(u64 player, u64 local_team) {
    if (!player || player == g_roblox->local_player)
        return false;

    if (local_team) {
        u64 their_team = g_roblox->read_ptr(player + c_offsets::Player_Team);
        if (their_team == local_team)
            return false;
    }

    u64 character = g_roblox->read_ptr(player + c_offsets::Player_ModelInstance);
    if (!character) return false;

    u64 humanoid = g_roblox->find_child(character, "Humanoid");
    if (!humanoid) return false;

    float health = 0.f;
    g_roblox->read(humanoid + c_offsets::Hum_Health, health);
    if (health <= 0.f) return false;

    return true;
}

vec2 c_aimbot::get_head_screen(u64 player) {
    u64 character = g_roblox->read_ptr(player + c_offsets::Player_ModelInstance);
    if (!character) return {};

    u64 head = g_roblox->find_child(character, "Head");
    if (!head) return {};

    vec3 head_pos = g_roblox->get_position(head);
    if (head_pos.x == 0.f && head_pos.y == 0.f && head_pos.z == 0.f)
        return {};

    vec2 screen{};
    if (!g_roblox->world_to_screen(head_pos, screen))
        return {};

    return screen;
}

vec2 c_aimbot::get_target(const vec2& cursor) {
    if (!g_roblox->players || !g_roblox->local_player)
        return {};

    u64 local_team = 0;
    if (g_vars->aimbot.team_check)
        local_team = g_roblox->read_ptr(g_roblox->local_player + c_offsets::Player_Team);

    if (g_vars->aimbot.preserve_target && locked_player) {
        if (!is_valid_target(locked_player, local_team)) {
            locked_player = 0;
        } else {
            vec2 screen = get_head_screen(locked_player);
            if (screen.x != 0.f || screen.y != 0.f) {
                float dx = screen.x - cursor.x;
                float dy = screen.y - cursor.y;
                if (std::sqrtf(dx * dx + dy * dy) < g_vars->aimbot.fov)
                    return screen;
            }
            locked_player = 0;
        }
    }

    float fov_px = g_vars->aimbot.fov * 0.5f;
    float best_dist = fov_px;
    vec2 best_pos = {};
    u64 best_player = 0;

    auto player_list = g_roblox->get_children(g_roblox->players);

    for (u64 player : player_list) {
        if (!is_valid_target(player, local_team))
            continue;

        vec2 screen = get_head_screen(player);
        if (screen.x == 0.f && screen.y == 0.f)
            continue;

        float dx = screen.x - cursor.x;
        float dy = screen.y - cursor.y;
        float dist = std::sqrtf(dx * dx + dy * dy);

        if (dist < best_dist) {
            best_dist = dist;
            best_pos = screen;
            best_player = player;
        }
    }

    if (g_vars->aimbot.preserve_target && best_player)
        locked_player = best_player;

    return best_pos;
}

void c_aimbot::render() {
    if (!g_vars->aimbot.enabled || !g_vars->aimbot.draw_fov)
        return;

    auto* draw = ImGui::GetBackgroundDrawList();
    if (!draw) return;

    vec2 cur = get_cursor();
    float radius = g_vars->aimbot.fov * 0.5f;

    g_draw_add->circle(draw, (int)cur.x, (int)cur.y, radius, true, ImColor(255, 255, 255, 80));
}

void c_aimbot::run() {
    if (!g_vars->aimbot.enabled)
        return;

    if (!g_vars->aimbot.key.held()) {
        locked_player = 0;
        return;
    }

    vec2 cursor = get_cursor();
    vec2 target = get_target(cursor);
    if (target.x == 0.f && target.y == 0.f)
        return;

    float dx = target.x - cursor.x;
    float dy = target.y - cursor.y;

    float smooth = g_vars->aimbot.smooth > 1.f ? g_vars->aimbot.smooth : 1.f;
    dx /= smooth;
    dy /= smooth;

    if (fabsf(dx) < 0.5f && fabsf(dy) < 0.5f)
        return;

    mouse_event(MOUSEEVENTF_MOVE, (DWORD)dx, (DWORD)dy, 0, 0);
}
