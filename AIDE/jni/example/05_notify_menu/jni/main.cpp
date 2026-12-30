/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ui.h"
#include "ani/ui/notify.h"

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::Begin("Notifications");

    if (ImGui::Button("Success")) {
        ani::notify("Operation completed", NotifyType::Success);
    }
    ImGui::SameLine();
    if (ImGui::Button("Warning")) {
        ani::notify("Something looks wrong", NotifyType::Warning);
    }
    ImGui::SameLine();
    if (ImGui::Button("Error")) {
        ani::notify("Operation failed", NotifyType::Error);
    }
    ImGui::SameLine();
    if (ImGui::Button("Info")) {
        ani::notify("Plain information", NotifyType::Info);
    }

    if (ImGui::Button("Long message")) {
        ani::notify("This toast keeps a longer message to show wrapping and timing.", NotifyType::Info, 6000);
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
