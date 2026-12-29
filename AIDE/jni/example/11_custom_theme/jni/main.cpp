/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ui.h"
#include "ani/ui/toggle.h"

static int s_theme = 0;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::Begin("Theme");

    const char *names[] = {"Dark", "Light", "Classic"};
    if (ImGui::Combo("Style", &s_theme, names, 3)) {
        if (s_theme == 0) {
            ImGui::StyleColorsDark();
        } else if (s_theme == 1) {
            ImGui::StyleColorsLight();
        } else {
            ImGui::StyleColorsClassic();
        }
    }

    ImGui::Separator();
    ImGui::Text("Sample widgets");
    ImGui::Button("Button");
    ImGui::SameLine();
    static bool flag = true;
    ani::ui::toggle("Toggle", &flag);
    static float value = 0.5f;
    ImGui::SliderFloat("Slider", &value, 0.0f, 1.0f);

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
