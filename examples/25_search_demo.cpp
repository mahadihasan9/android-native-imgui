/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <string>
#include <vector>

#include "ani/ui.h"
#include "ani/ui/search.h"

static const std::vector<std::string> kItems = {
    "Alpha", "Bravo", "Charlie", "Delta", "Echo", "Foxtrot",
    "Golf", "Hotel", "India", "Juliet", "Kilo", "Lima",
};

static const nlohmann::json kSettings = {
    {"theme", "dark"},
    {"font_size", 18},
    {"touch_through", false},
    {"autosave", true},
};

static int s_selected = 0;
static std::string s_setting_result = "No setting selected.";

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(100, 140), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560, 720), ImGuiCond_FirstUseEver);
    ImGui::Begin("Search");

    ImGui::Text("Vector searchBar: type to filter, then tap an item.");
    ImGui::Separator();
    if (ImGui::BeginChild("vector_search", ImVec2(0, 230))) {
        if (ani::ui::searchBar("Filter items", kItems, &s_selected)) {
        }
    }
    ImGui::EndChild();
    ImGui::Text("Selected: %s", kItems[s_selected].c_str());

    ImGui::Separator();
    ImGui::Text("JSON object searchBar: searches by key, shows key: value.");
    if (ImGui::BeginChild("json_search", ImVec2(0, 180))) {
        std::string key;
        std::string value;
        if (ani::ui::searchBar("Filter settings", kSettings, &key, &value)) {
            s_setting_result = key + " = " + value;
        }
    }
    ImGui::EndChild();
    ImGui::TextWrapped("%s", s_setting_result.c_str());

    if (ImGui::Button("Reset selection")) {
        s_selected = 0;
        s_setting_result = "No setting selected.";
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
