/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ui.h"
#include "ani/ui/spinner.h"

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(100, 140), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560, 460), ImGuiCond_FirstUseEver);
    ImGui::Begin("Spinners");

    ImGui::Text("Animated loading spinners from imgui-spinner.");
    ImGui::Separator();

    const ImColor accent(0.42f, 0.78f, 0.98f, 1.0f);
    const ImColor dim(0.24f, 0.28f, 0.38f, 1.0f);

    if (ImGui::BeginTable("spinners", 3, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImSpinner::SpinnerAng("ang", 24.0f, 4.0f, accent, dim, 2.8f);
        ImGui::TextUnformatted("Ang");
        ImGui::TableSetColumnIndex(1);
        ImSpinner::SpinnerRainbow("rainbow", 24.0f, 4.0f, accent, 6.0f);
        ImGui::TextUnformatted("Rainbow");
        ImGui::TableSetColumnIndex(2);
        ImSpinner::SpinnerPulsar("pulsar", 24.0f, 4.0f, dim, 2.8f);
        ImGui::TextUnformatted("Pulsar");

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImSpinner::SpinnerBounceDots("bounce", 5.0f, 3.0f, accent, 2.8f, 3);
        ImGui::TextUnformatted("Bounce dots");
        ImGui::TableSetColumnIndex(1);
        ImSpinner::SpinnerFadeBars("bars", 6.0f, accent, 2.8f, 3);
        ImGui::TextUnformatted("Fade bars");
        ImGui::TableSetColumnIndex(2);
        ImSpinner::SpinnerMorphShape("morph", 20.0f, 4.0f, accent, 1.2f);
        ImGui::TextUnformatted("Morph");

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImSpinner::SpinnerFilling("fill", 18.0f, 4.0f, accent, dim, 2.8f);
        ImGui::TextUnformatted("Filling");
        ImGui::TableSetColumnIndex(1);
        ImSpinner::SpinnerClock("clock", 20.0f, 4.0f, accent, dim, 2.8f);
        ImGui::TextUnformatted("Clock");
        ImGui::TableSetColumnIndex(2);
        ImSpinner::SpinnerWiperArrow("wiper", 20.0f, 4.0f, accent, 1.2f);
        ImGui::TextUnformatted("Wiper");
        ImGui::EndTable();
    }

    ImGui::Separator();
    ImGui::Text("Spinners animate automatically every frame.");

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
