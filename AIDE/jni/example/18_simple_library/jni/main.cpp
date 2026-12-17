/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ani.h"
#include "simplemath/simplemath.h"

static int s_a = 12;
static int s_b = 30;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(520, 300), ImGuiCond_FirstUseEver);
    ImGui::Begin("Simple library");

    ImGui::TextWrapped("simplemath::sum() lives in libs/simplemath and is described by "
                       "simplemath.txt. It is linked into every CMake and AIDE executable. "
                       "Add your own library the same way.");

    ImGui::InputInt("A", &s_a);
    ImGui::InputInt("B", &s_b);
    ImGui::Separator();
    ImGui::Text("sum(%d, %d) = %d", s_a, s_b, simplemath::sum(s_a, s_b));

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
