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
        ani::ui::spinner("ang", ani::ui::SpinnerType::Ang, accent, nullptr, 24.0f, 4.0f, 2.8f);
        ImGui::TextUnformatted("Ang");
        ImGui::TableSetColumnIndex(1);
        ani::ui::spinner("rainbow", ani::ui::SpinnerType::Rainbow, accent, nullptr, 24.0f, 4.0f, 6.0f);
        ImGui::TextUnformatted("Rainbow");
        ImGui::TableSetColumnIndex(2);
        ani::ui::spinner("pulsar", ani::ui::SpinnerType::Pulsar, dim, nullptr, 24.0f, 4.0f, 2.8f);
        ImGui::TextUnformatted("Pulsar");

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ani::ui::spinner("bounce", ani::ui::SpinnerType::BounceDots, accent, nullptr, 5.0f, 3.0f, 2.8f);
        ImGui::TextUnformatted("Bounce dots");
        ImGui::TableSetColumnIndex(1);
        ani::ui::spinner("bars", ani::ui::SpinnerType::FadeBars, accent, nullptr, 6.0f, 3.0f, 2.8f);
        ImGui::TextUnformatted("Fade bars");
        ImGui::TableSetColumnIndex(2);
        ani::ui::spinner("morph", ani::ui::SpinnerType::Morph, accent, nullptr, 20.0f, 4.0f, 1.2f);
        ImGui::TextUnformatted("Morph");

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ani::ui::spinner("fill", ani::ui::SpinnerType::Filling, accent, nullptr, 18.0f, 4.0f, 2.8f);
        ImGui::TextUnformatted("Filling");
        ImGui::TableSetColumnIndex(1);
        ani::ui::spinner("clock", ani::ui::SpinnerType::Clock, accent, nullptr, 20.0f, 4.0f, 2.8f);
        ImGui::TextUnformatted("Clock");
        ImGui::TableSetColumnIndex(2);
        ani::ui::spinner("wiper", ani::ui::SpinnerType::Wiper, accent, nullptr, 20.0f, 4.0f, 1.2f);
        ImGui::TextUnformatted("Wiper");
        ImGui::EndTable();
    }

    ImGui::Separator();
    ImGui::Text("Unified ani::ui::spinner / loading helpers");
    ani::ui::spinner("unified", ani::ui::SpinnerType::Dots, accent, nullptr, 16.0f, 3.0f, 2.8f);
    ImGui::SameLine();
    static bool s_loading = true;
    if (ani::ui::loading("loading", &s_loading, "Loading example...", accent)) {
        ImGui::SameLine();
        ImGui::TextDisabled("(active)");
    }
    ImGui::Checkbox("Loading active", &s_loading);
    ImGui::Separator();
    ImGui::Text("Spinners animate automatically every frame.");

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
