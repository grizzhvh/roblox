#include "menu.h"
#include "../../config/config.h"

// this owrks like shit
static void keybind_button(const char* label, keybind& kb) {
    static int wait_frames = 0;

    char buf[64];
    if (kb.waiting)
        sprintf_s(buf, "[...]##%s", label);
    else
        sprintf_s(buf, "[%s]##%s", kb.name(), label);

    ImGui::SameLine();
    if (ImGui::SmallButton(buf)) {
        kb.waiting = true;
        wait_frames = 3;
    }

    if (kb.waiting) {
        if (wait_frames > 0) {
            wait_frames--;
            return;
        }
        for (int vk = 1; vk < 256; vk++) {
            if (vk == VK_LBUTTON) continue;
            if (vk == VK_ESCAPE) {
                if (GetAsyncKeyState(VK_ESCAPE) & 1) {
                    kb.key = 0;
                    kb.waiting = false;
                    break;
                }
                continue;
            }
            if (GetAsyncKeyState(vk) & 1) {
                kb.key = vk;
                kb.waiting = false;
                break;
            }
        }
    }
}

void c_menu::render()
{
    ImGui::SetNextWindowSize(ImVec2(420, 360), ImGuiCond_FirstUseEver);

    ImGui::Begin("roblox", nullptr,
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoSavedSettings
    );

    if (ImGui::BeginTabBar("##tabs")) {

        if (ImGui::BeginTabItem("aimbot")) {
            ImGui::Checkbox("enabled", &g_vars->aimbot.enabled);
            ImGui::Separator();

            if (g_vars->aimbot.enabled) {
                ImGui::Text("key");
                keybind_button("aim_key", g_vars->aimbot.key);

                ImGui::SliderFloat("fov", &g_vars->aimbot.fov, 20.f, 600.f);
                ImGui::SliderFloat("smooth", &g_vars->aimbot.smooth, 1.f, 20.f);
                ImGui::Checkbox("draw fov", &g_vars->aimbot.draw_fov);
                ImGui::Checkbox("team check", &g_vars->aimbot.team_check);
                ImGui::Checkbox("preserve target", &g_vars->aimbot.preserve_target);
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("esp")) {
            ImGui::Checkbox("enabled", &g_vars->esp.players.enabled);
            ImGui::Separator();

            if (g_vars->esp.players.enabled) {
                ImGui::Checkbox("name", &g_vars->esp.players.name);
                ImGui::Checkbox("box", &g_vars->esp.players.box);
                ImGui::Checkbox("health bar", &g_vars->esp.players.healthbar);
                ImGui::Checkbox("distance", &g_vars->esp.players.distance);
                ImGui::Checkbox("team check", &g_vars->esp.players.team_check);
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("movement")) {
            ImGui::Checkbox("walkspeed", &g_vars->movement.walkspeed_enabled);
            if (g_vars->movement.walkspeed_enabled)
                ImGui::SliderFloat("##walkspeed", &g_vars->movement.walkspeed, 0.f, 200.f);

            ImGui::Checkbox("jump power", &g_vars->movement.jumppower_enabled);
            if (g_vars->movement.jumppower_enabled)
                ImGui::SliderFloat("##jumppower", &g_vars->movement.jumppower, 0.f, 500.f);

            ImGui::Checkbox("gravity", &g_vars->movement.gravity_enabled);
            if (g_vars->movement.gravity_enabled)
                ImGui::SliderFloat("##gravity", &g_vars->movement.gravity, 0.f, 800.f);

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("settings")) {
            ImGui::Checkbox("optimized rendering", &g_vars->menu.optimized_rendering);

            ImGui::Separator();
            ImGui::Text("keybinds");

            ImGui::Text("menu toggle");
            keybind_button("menu_toggle", g_vars->keybinds.menu_toggle);

            ImGui::Text("exit");
            keybind_button("exit_key", g_vars->keybinds.exit);

            ImGui::Separator();
            ImGui::Text("config");

            static char config_name[64] = "";
            static int selected = -1;
            static std::vector<std::string> configs;
            static bool needs_refresh = true;

            if (needs_refresh) {
                configs = config::list();
                needs_refresh = false;
            }

            ImGui::SetNextItemWidth(200.f);
            if (ImGui::BeginListBox("##configs", ImVec2(200, 80))) {
                for (int i = 0; i < (int)configs.size(); i++) {
                    bool is_selected = (selected == i);
                    if (ImGui::Selectable(configs[i].c_str(), is_selected)) {
                        selected = i;
                        strcpy_s(config_name, configs[i].c_str());
                    }
                }
                ImGui::EndListBox();
            }

            ImGui::SetNextItemWidth(200.f);
            ImGui::InputText("##name", config_name, sizeof(config_name));

            ImGui::SameLine();
            if (ImGui::SmallButton("save")) {
                if (config_name[0] && config::save(config_name))
                    needs_refresh = true;
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("load")) {
                if (config_name[0])
                    config::load(config_name);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("delete")) {
                if (config_name[0] && config::remove(config_name)) {
                    config_name[0] = '\0';
                    selected = -1;
                    needs_refresh = true;
                }
            }

            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}
