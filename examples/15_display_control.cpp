/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/config.h"
#include "ani/ui.h"
#include "ani/ui/notify.h"
#include "ani/ui/toggle.h"

static bool s_touch_through = false;
static bool s_block = false;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(90, 120), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(760, 480), ImGuiCond_FirstUseEver);
    ImGui::Begin("Display and control");

    ImGui::Text("Screen: %d x %d", ani::screenWidth(), ani::screenHeight());
    ImGui::Text("Touch through: %s", ani::touchThrough() ? "true" : "false");
    ImGui::Text("Config: %s", ani::configPath().c_str());

    ImGui::Separator();
    ImGui::TextWrapped("Touch through false keeps menu touches inside the menu. "
                       "True sends every touch to the app below.");
    if (ani::ui::toggle("Touch through", &s_touch_through)) {
        ani::setTouchThrough(s_touch_through);
        ani::notify(s_touch_through ? "All touches pass through" : "Menu touches are captured", NotifyType::Success);
    }

    ImGui::Separator();
    ImGui::TextWrapped("Blocking screenshots recreates the surface, so the menu is rebuilt.");
    if (ani::ui::toggle("Block screenshots", &s_block)) {
        ani::blockSS(s_block);
        ani::notify(s_block ? "Screenshot blocking on" : "Screenshot blocking off", NotifyType::Success);
    }

    ImGui::Separator();
    if (ImGui::Button("Exit menu")) {
        ImGui::OpenPopup("Exit");
    }
    if (ImGui::BeginPopupModal("Exit", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Close the menu?");
        if (ImGui::Button("Yes")) {
            ani::requestExit();
        }
        ImGui::SameLine();
        if (ImGui::Button("No")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::End();
}
