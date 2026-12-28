/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ui.h"
#include "ani/ui/knob.h"

static float s_gain = 4.2f;
static float s_tone = 0.55f;
static float s_mix = 72.0f;
static int s_quality = 6;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(100, 140), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560, 560), ImGuiCond_FirstUseEver);
    ImGui::Begin("Knobs");

    ImGui::Text("Drag a knob up or down to change its value.");
    ImGui::Separator();

    if (ImGui::BeginTable("knobs", 2, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGuiKnobs::Knob("Gain", &s_gain, 0.0f, 10.0f, 0.05f, "%.2f",
                         ImGuiKnobVariant_Wiper);
        ImGui::TableSetColumnIndex(1);
        ImGuiKnobs::Knob("Tone", &s_tone, 0.0f, 1.0f, 0.01f, "%.2f",
                         ImGuiKnobVariant_Tick);

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGuiKnobs::Knob("Mix", &s_mix, 0.0f, 100.0f, 0.5f, "%.0f%%",
                         ImGuiKnobVariant_Dot);
        ImGui::TableSetColumnIndex(1);
        ImGuiKnobs::KnobInt("Quality", &s_quality, 1, 10, 0.1f, "%d",
                            ImGuiKnobVariant_Stepped);
        ImGui::EndTable();
    }

    ImGui::Separator();
    ImGui::Text("Gain %.2f   Tone %.2f   Mix %.0f%%   Quality %d",
                s_gain, s_tone, s_mix, s_quality);

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
