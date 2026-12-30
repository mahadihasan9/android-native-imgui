/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ui.h"
#include "ani/ui/notify.h"
#include "ani/ui/toggle.h"

static bool s_touch = false;
static int s_count = 0;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(420, 240), ImGuiCond_FirstUseEver);
    ImGui::Begin("Buttons and toggles");

    if (ImGui::Button("Tap me")) {
        ++s_count;
    }
    ImGui::Text("count: %d", s_count);
    ImGui::SameLine();
    if (ImGui::Button("Reset")) {
        s_count = 0;
    }

    ImGui::Separator();
    if (ani::ui::toggle("Touch through", &s_touch)) {
        ani::setTouchThrough(s_touch);
        ani::notify(s_touch ? "Touches pass through" : "Touches captured", NotifyType::Success);
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
