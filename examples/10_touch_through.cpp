/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ui.h"
#include "ani/ui/toggle.h"

static bool s_touch = false;
static bool s_block = false;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(460, 360), ImGuiCond_FirstUseEver);
    ImGui::Begin("Touch and screenshot");

    ImGui::TextWrapped("Touch through off: touches on this window never reach the app. "
                       "Touch through on: every touch is forwarded.");
    if (ani::ui::toggle("Touch through", &s_touch)) {
        ani::setTouchThrough(s_touch);
    }

    ImGui::Separator();
    ImGui::TextWrapped("Screenshot blocking recreates the surface, so the menu may flicker once.");
    if (ani::ui::toggle("Block screenshot", &s_block)) {
        ani::blockSS(s_block);
    }

    ImGui::Separator();
    ImGui::Text("touchThrough() reports: %s", ani::touchThrough() ? "true" : "false");
    ImGui::Text("window: %dx%d", ani::screenWidth(), ani::screenHeight());

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
