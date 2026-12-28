#include "esp.h"
#include <imgui/imgui.h>
#include <format>
#include <cmath>

ImColor c_esp::health_color(float health, float max_health) {
    float ratio = (max_health > 0.f) ? std::clamp(health / max_health, 0.f, 1.f) : 1.f;
    return ImColor(1.f - ratio, ratio, 0.f, 1.f);
}

void c_esp::render() {
    if (!g_vars->esp.players.enabled)
        return;

    if (!g_roblox->players || !g_roblox->local_player)
        return;

    auto* draw = ImGui::GetBackgroundDrawList();
    if (!draw) return;

    vec3 local_pos{};
    u64 local_root = g_roblox->get_root_part();
    if (local_root)
        local_pos = g_roblox->get_position(local_root);

    auto player_list = g_roblox->get_children(g_roblox->players);

    u64 local_team = 0;
    if (g_vars->esp.players.team_check)
        local_team = g_roblox->read_ptr(g_roblox->local_player + c_offsets::Player_Team);

    for (u64 player : player_list) {
        if (player == g_roblox->local_player)
            continue;

        if (local_team) {
            u64 their_team = g_roblox->read_ptr(player + c_offsets::Player_Team);
            if (their_team == local_team)
                continue;
        }

        u64 character = g_roblox->read_ptr(player + c_offsets::Player_ModelInstance);
        if (!character) continue;

        u64 root_part = g_roblox->find_child(character, "HumanoidRootPart");
        if (!root_part) continue;

        vec3 pos = g_roblox->get_position(root_part);
        if (pos.x == 0.f && pos.y == 0.f && pos.z == 0.f)
            continue;

        vec3 head_pos = pos;
        head_pos.y += 3.5f;

        vec3 feet_pos = pos;
        feet_pos.y -= 3.5f;

        // the w2s looks like shit for some reason
        //w ho cares 
        vec2 screen_head{}, screen_feet{};
        if (!g_roblox->world_to_screen(head_pos, screen_head))
            continue;
        if (!g_roblox->world_to_screen(feet_pos, screen_feet))
            continue;

        float box_h = screen_feet.y - screen_head.y;
        if (box_h < 4.f) continue;

        float box_w = box_h * 0.5f;
        float box_x = screen_head.x - box_w * 0.5f;
        float box_y = screen_head.y;

        int bx = (int)std::round(box_x);
        int by = (int)std::round(box_y);
        int bw = (int)std::round(box_w);
        int bh = (int)std::round(box_h);

        if (g_vars->esp.players.box)
            g_draw_add->box(draw, bx, by, bw, bh, true, ImColor(255, 255, 255));

        std::string name = g_roblox->read_roblox_string(player + c_offsets::Player_DisplayName);

        if (g_vars->esp.players.name && !name.empty())
            g_draw_add->string(draw, fonts::FONT_INTER_ESP,
                bx + bw / 2, by - 16, true,
                e_text_align::TEXT_CENTER, ImColor(255, 255, 255), name);

        u64 humanoid = g_roblox->find_child(character, "Humanoid");
        float health = 0.f, max_health = 100.f;
        if (humanoid) {
            g_roblox->read(humanoid + c_offsets::Hum_Health, health);
            g_roblox->read(humanoid + c_offsets::Hum_MaxHealth, max_health);
        }

        if (g_vars->esp.players.healthbar && humanoid) {
            float hp = std::clamp(health / max_health, 0.f, 1.f);
            auto col = health_color(health, max_health);

            constexpr int bar_w = 2;
            constexpr int bar_gap = 4;

            int bar_x = bx - bar_w - bar_gap;
            int bar_y = by - 1;
            int bar_h = bh;
            int filled = (int)std::round(bar_h * hp);
            int hp_y = bar_y + bar_h - filled;

            g_draw_add->filled_box(draw, bar_x - 1, bar_y - 1, bar_w + 2, bar_h + 2, ImColor(0, 0, 0, 255));
            g_draw_add->filled_box(draw, bar_x, bar_y, bar_w, bar_h, ImColor(0, 0, 0, 100));
            if (filled > 0)
                g_draw_add->filled_box(draw, bar_x, hp_y, bar_w, filled, col);

            if (health < max_health)
                g_draw_add->string(draw, fonts::FONT_INTER_ESP,
                    bar_x - 3, hp_y - 8, true,
                    e_text_align::TEXT_RIGHT, ImColor(255, 255, 255),
                    std::to_string((int)health));
        }

        if (g_vars->esp.players.distance) {
            float dist = glm::length(pos - local_pos) / 3.f;
            std::string dist_text = std::format("[{}m]", (int)dist);

            g_draw_add->string(draw, fonts::FONT_INTER_ESP,
                bx + bw / 2, by + bh + 2, true,
                e_text_align::TEXT_CENTER, ImColor(255, 255, 255), dist_text);
        }
    }
}
