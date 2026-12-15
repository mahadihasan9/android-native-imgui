/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <unistd.h>

#include "ani/ani.h"

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::Begin("Hello");
    ImGui::Text("android-native-imgui is running.");
    ImGui::Text("pid: %d", getpid());
    ImGui::Separator();
    if (ImGui::Button("Close")) {
        ani::requestExit();
    }
    ImGui::End();
}
