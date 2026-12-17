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

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(420, 300), ImGuiCond_FirstUseEver);
    ImGui::Begin("Config");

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

    ImGui::TextWrapped("%s", configPath().c_str());

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
