/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ani.h"

static float s_color[4] = {0.35f, 0.65f, 0.95f, 1.0f};
static float s_value = 0.5f;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(440, 300), ImGuiCond_FirstUseEver);
    ImGui::Begin("Sliders and color");

    ImGui::SliderFloat("Value", &s_value, 0.0f, 1.0f, "%.3f");
    ImGui::SliderFloat2("Range", s_color, 0.0f, 1.0f);
    ImGui::ColorEdit4("Color", s_color, ImGuiColorEditFlags_NoInputs);

    ImDrawList *draw = ImGui::GetForegroundDrawList();
    ImVec2 size = ImGui::GetIO().DisplaySize;
    float radius = 90.0f + s_value * 160.0f;
    ImU32 color = ImGui::ColorConvertFloat4ToU32(ImVec4(s_color[0], s_color[1], s_color[2], 0.55f));
    draw->AddCircleFilled(ImVec2(size.x * 0.5f, size.y * 0.72f), radius, color, 64);

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
