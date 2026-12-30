/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>
#include <string>

#include "ani/config.h"
#include "ani/ui.h"
#include "ani/ui/notify.h"

static char s_name[64] = "player";
static int s_level = 3;
static char s_password[64] = "mypass";
static char s_path[256] = "";
static bool s_path_ready = false;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(460, 340), ImGuiCond_FirstUseEver);
    ImGui::Begin("Config");

    if (!s_path_ready) {
        s_path_ready = true;
        std::snprintf(s_path, sizeof(s_path), "%s", ani::configPath().c_str());
    }

    ImGui::InputText("Name", s_name, sizeof(s_name));
    ImGui::SliderInt("Level", &s_level, 1, 100);
    ImGui::InputText("Path", s_path, sizeof(s_path));
    ImGui::TextDisabled("Use a full file path including the filename.");
    ImGui::InputText("Password", s_password, sizeof(s_password));
    ImGui::TextDisabled("Empty password saves/loads plain JSON; non-empty encrypts.");

    if (ImGui::Button("Save")) {
        nlohmann::json data;
        data["name"] = s_name;
        data["level"] = s_level;
        const char *password = s_password[0] ? s_password : nullptr;
        ani::saveConfig(data, s_path, password);
        ani::notify(password ? "Saved encrypted" : "Saved as plain JSON", NotifyType::Success);
    }
    ImGui::SameLine();
    if (ImGui::Button("Load")) {
        const char *password = s_password[0] ? s_password : nullptr;
        nlohmann::json data = ani::loadConfig(password, s_path);
        if (data.is_object() && !data.empty()) {
            std::snprintf(s_name, sizeof(s_name), "%s",
                          data.value("name", std::string("player")).c_str());
            s_level = data.value("level", 3);
            ani::notify("Loaded", NotifyType::Success);
        } else {
            ani::notify("No config found or wrong password", NotifyType::Warning);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset path")) {
        std::snprintf(s_path, sizeof(s_path), "%s", ani::configPath().c_str());
    }

    ImGui::Separator();
    ImGui::TextDisabled("Default path: %s", ani::configPath().c_str());

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
