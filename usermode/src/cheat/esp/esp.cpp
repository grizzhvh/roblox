#include "esp.h"
#include <imgui/imgui.h>
#include <format>
#include <cmath>

ImColor c_esp::health_color(float health, float max_health) {
    float ratio = (max_health > 0.f) ? std::clamp(health / max_health, 0.f, 1.f) : 1.f;
    return ImColor(1.f - ratio, ratio, 0.f, 1.f);
}

void c_esp::add_part_bounds(u64 part, float hw, float hh, float hd, vec2* points, int& count) {
    if (!part) return;
    cframe cf = g_roblox->get_cframe(part);
    if (cf.data[9] == 0.f && cf.data[10] == 0.f && cf.data[11] == 0.f) return;

    vec3 pos = cf.position();
    vec3 r = cf.right();
    vec3 u = cf.up();
    vec3 l = cf.look();

    for (int x = -1; x <= 1; x += 2) {
        for (int y = -1; y <= 1; y += 2) {
            for (int z = -1; z <= 1; z += 2) {
                vec3 corner = {
                    pos.x + r.x * (x * hw) + u.x * (y * hh) + l.x * (z * hd),
                    pos.y + r.y * (x * hw) + u.y * (y * hh) + l.y * (z * hd),
                    pos.z + r.z * (x * hw) + u.z * (y * hh) + l.z * (z * hd)
                };

                vec2 screen{};
                if (g_roblox->world_to_screen(corner, screen))
                    points[count++] = screen;
            }
        }
    }
}

void c_esp::add_head_bounds(u64 head, float radius, vec2* points, int& count) {
    if (!head) return;
    vec3 pos = g_roblox->get_position(head);
    if (pos.x == 0.f && pos.y == 0.f && pos.z == 0.f) return;

    for (int i = 0; i < 8; i++) {
        float angle = (i / 8.f) * 6.28318f;
        vec3 p = { pos.x + cosf(angle) * radius, pos.y, pos.z + sinf(angle) * radius };
        vec2 screen{};
        if (g_roblox->world_to_screen(p, screen))
            points[count++] = screen;
    }

    vec2 top{}, bot{};
    if (g_roblox->world_to_screen({ pos.x, pos.y + radius, pos.z }, top))
        points[count++] = top;
    if (g_roblox->world_to_screen({ pos.x, pos.y - radius * 0.5f, pos.z }, bot))
        points[count++] = bot;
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

    float sw = (float)ctx->screen_width;
    float sh = (float)ctx->screen_height;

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

        u64 head = g_roblox->find_child(character, "Head");
        if (!head) continue;

        u64 torso = g_roblox->find_child(character, "Torso");
        bool is_r6 = (torso != 0);

        vec2 screen_points[200];
        int point_count = 0;

        if (is_r6) {
            add_head_bounds(head, 1.f, screen_points, point_count);
            add_part_bounds(torso, 1.f, 1.f, 0.5f, screen_points, point_count);

            u64 ra = g_roblox->find_child(character, "Right Arm");
            u64 la = g_roblox->find_child(character, "Left Arm");
            u64 rl = g_roblox->find_child(character, "Right Leg");
            u64 ll = g_roblox->find_child(character, "Left Leg");

            add_part_bounds(ra, 0.5f, 1.f, 0.5f, screen_points, point_count);
            add_part_bounds(la, 0.5f, 1.f, 0.5f, screen_points, point_count);
            add_part_bounds(rl, 0.5f, 1.f, 0.5f, screen_points, point_count);
            add_part_bounds(ll, 0.5f, 1.f, 0.5f, screen_points, point_count);
        } else {
            u64 upper_torso = g_roblox->find_child(character, "UpperTorso");
            u64 rh = g_roblox->find_child(character, "RightHand");
            u64 lh = g_roblox->find_child(character, "LeftHand");
            u64 rf = g_roblox->find_child(character, "RightFoot");
            u64 lf = g_roblox->find_child(character, "LeftFoot");

            add_head_bounds(head, 0.8f, screen_points, point_count);
            add_part_bounds(upper_torso, 0.8f, 0.75f, 0.4f, screen_points, point_count);
            add_part_bounds(rh, 0.4f, 0.4f, 0.4f, screen_points, point_count);
            add_part_bounds(lh, 0.4f, 0.4f, 0.4f, screen_points, point_count);
            add_part_bounds(rf, 0.4f, 0.35f, 0.6f, screen_points, point_count);
            add_part_bounds(lf, 0.4f, 0.35f, 0.6f, screen_points, point_count);
        }

        if (point_count < 3) continue;

        float min_x = 999999.f, min_y = 999999.f;
        float max_x = -999999.f, max_y = -999999.f;

        for (int i = 0; i < point_count; i++) {
            min_x = (std::min)(min_x, screen_points[i].x);
            min_y = (std::min)(min_y, screen_points[i].y);
            max_x = (std::max)(max_x, screen_points[i].x);
            max_y = (std::max)(max_y, screen_points[i].y);
        }

        float box_w = max_x - min_x;
        float box_h = max_y - min_y;

        if (box_w > sw * 1.5f || box_h > sh * 1.5f) continue;
        if (box_h < 4.f) continue;

        int bx = (int)std::round(min_x);
        int by = (int)std::round(min_y);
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

        vec3 pos = g_roblox->get_position(head);
        if (g_vars->esp.players.distance) {
            float dist = glm::length(pos - local_pos) / 3.f;
            std::string dist_text = std::format("[{}m]", (int)dist);

            g_draw_add->string(draw, fonts::FONT_INTER_ESP,
                bx + bw / 2, by + bh + 2, true,
                e_text_align::TEXT_CENTER, ImColor(255, 255, 255), dist_text);
        }
    }
}
