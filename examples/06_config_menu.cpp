/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>

#include "ani/ani.h"

static char s_name[64] = "player";
static int s_level = 3;
static bool s_encrypted = true;
static char s_password[64] = "mypass";
static char s_path[256] = "";
static bool s_path_ready = false;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(420, 300), ImGuiCond_FirstUseEver);
    ImGui::Begin("Config");

    if (!s_path_ready) {
        s_path_ready = true;
        std::snprintf(s_path, sizeof(s_path), "%s", configPath().c_str());
    }

    ImGui::InputText("Name", s_name, sizeof(s_name));
    ImGui::SliderInt("Level", &s_level, 1, 100);
    ImGui::Toggle("Encrypted", &s_encrypted);

    if (ImGui::Button("Save")) {
        nlohmann::json data;
        data["name"] = s_name;
        data["level"] = s_level;
        saveConfig(data, s_encrypted);
        notify("Saved", 0);
    }
    ImGui::SameLine();
    if (ImGui::Button("Save plain")) {
        nlohmann::json data;
        data["name"] = s_name;
        data["level"] = s_level;
        saveConfig(data);
        notify("Saved as plain JSON", 0);
    }
    ImGui::SameLine();
    if (ImGui::Button("Load")) {
        nlohmann::json data = loadConfig();
        std::snprintf(s_name, sizeof(s_name), "%s", data.value("name", std::string("player")).c_str());
        s_level = data.value("level", 3);
        notify("Loaded", 0);
    }

    ImGui::Separator();
    ImGui::Text("Custom path + password");
    ImGui::TextDisabled("Use a full file path including the filename.");
    ImGui::InputText("Path", s_path, sizeof(s_path));
    ImGui::InputText("Password", s_password, sizeof(s_password));
    if (ImGui::Button("Save password")) {
        nlohmann::json data;
        data["name"] = s_name;
        data["level"] = s_level;
        saveConfig(data, s_path, s_password);
        notify("Saved with password", 0);
    }
    ImGui::SameLine();
    if (ImGui::Button("Load password")) {
        nlohmann::json data = loadConfig(s_password, s_path);
        std::snprintf(s_name, sizeof(s_name), "%s", data.value("name", std::string("player")).c_str());
        s_level = data.value("level", 3);
        notify("Loaded with password", 0);
    }

    ImGui::TextWrapped("%s", configPath().c_str());

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
