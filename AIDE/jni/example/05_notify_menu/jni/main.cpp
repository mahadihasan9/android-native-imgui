/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ani.h"

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::Begin("Notifications");

    if (ImGui::Button("Success")) {
        notify("Operation completed", 0);
    }
    ImGui::SameLine();
    if (ImGui::Button("Warning")) {
        notify("Something looks wrong", 1);
    }
    ImGui::SameLine();
    if (ImGui::Button("Error")) {
        notify("Operation failed", 2);
    }
    ImGui::SameLine();
    if (ImGui::Button("Info")) {
        notify("Plain information", 3);
    }

    if (ImGui::Button("Long message")) {
        notify("This toast keeps a longer message to show wrapping and timing.", 3, 6000);
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
