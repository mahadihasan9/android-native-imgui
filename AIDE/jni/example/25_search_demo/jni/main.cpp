/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ui.h"
#include "ani/ui/search.h"

static const char *kItems[] = {
    "Alpha", "Bravo", "Charlie", "Delta", "Echo", "Foxtrot",
    "Golf", "Hotel", "India", "Juliet", "Kilo", "Lima",
};

static int s_selected = 0;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(100, 140), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560, 660), ImGuiCond_FirstUseEver);
    ImGui::Begin("Search");

    ImGui::Text("Type to filter the list, then tap an item.");
    ImGui::Separator();

    if (ImSearch::BeginSearch()) {
        ImSearch::SearchBar("Filter items");
        ImGui::Separator();
        for (int i = 0; i < static_cast<int>(sizeof(kItems) / sizeof(kItems[0])); ++i) {
            ImSearch::SearchableItem(kItems[i], [i](const char *name) {
                if (ImGui::Selectable(name, s_selected == i)) {
                    s_selected = i;
                }
            });
        }
        ImSearch::EndSearch();
    }

    ImGui::Separator();
    ImGui::Text("Selected: %s", kItems[s_selected]);
    if (ImGui::Button("Reset selection")) {
        s_selected = 0;
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
