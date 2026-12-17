/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ani.h"

static bool s_show_a = true;
static bool s_show_b = true;
static bool s_show_c = false;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(90, 120), ImGuiCond_FirstUseEver);
    ImGui::Begin("Windows");
    ImGui::Text("Toggle extra windows.");
    ImGui::Checkbox("Alpha", &s_show_a);
    ImGui::Checkbox("Beta", &s_show_b);
    ImGui::Checkbox("Gamma", &s_show_c);

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();

    if (s_show_a) {
        ImGui::SetNextWindowPos(ImVec2(520, 140), ImGuiCond_FirstUseEver);
        ImGui::Begin("Alpha");
        ImGui::Text("Alpha window");
        ImGui::End();
    }
    if (s_show_b) {
        ImGui::SetNextWindowPos(ImVec2(520, 320), ImGuiCond_FirstUseEver);
        ImGui::Begin("Beta");
        ImGui::Text("Beta window");
        ImGui::End();
    }
    if (s_show_c) {
        ImGui::SetNextWindowPos(ImVec2(520, 500), ImGuiCond_FirstUseEver);
        ImGui::Begin("Gamma");
        ImGui::Text("Gamma window");
        ImGui::End();
    }
}
