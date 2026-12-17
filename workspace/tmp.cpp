/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>

#include "ani/ani.h"

static bool s_demo = false;
static bool s_enabled = true;
static int s_count = 4;
static float s_value = 0.35f;
static float s_color[4] = {0.42f, 0.78f, 0.98f, 1.0f};
static char s_text[128] = "Pure ImGui window";
static int s_tab = 0;

void ui_main() {
    ImGuiIO &io = ImGui::GetIO();
    ImVec2 center(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);

    ImGui::SetNextWindowPos(center, ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x * 0.70f, 0.0f), ImGuiCond_FirstUseEver);

    ImGui::Begin("Pure ImGui");

    ImGui::TextWrapped("This workspace uses only standard Dear ImGui widgets. "
                       "No toggles, notifications, config or custom helpers.");
    ImGui::Separator();

    if (ImGui::BeginTabBar("pure-tabs")) {
        if (ImGui::BeginTabItem("Controls")) {
            ImGui::Checkbox("Enabled", &s_enabled);
            ImGui::SliderInt("Count", &s_count, 1, 16);
            ImGui::SliderFloat("Value", &s_value, 0.0f, 1.0f, "%.2f");
            ImGui::ColorEdit4("Color", s_color);
            ImGui::InputText("Text", s_text, sizeof(s_text));
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Layout")) {
            ImGui::Text("Left");
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(s_color[0], s_color[1], s_color[2], 1.0f), "%s", s_text);
            ImGui::Separator();
            ImGui::ProgressBar(s_value, ImVec2(-1.0f, 0.0f));
            ImGui::Separator();
            ImGui::TextDisabled("Screen: %d x %d", ani::screenWidth(), ani::screenHeight());
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Demo")) {
            ImGui::TextWrapped("The official Dear ImGui demo is the best widget reference.");
            ImGui::Checkbox("Show demo window", &s_demo);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::Separator();
    if (ImGui::Button("Reset")) {
        s_enabled = true;
        s_count = 4;
        s_value = 0.35f;
        std::snprintf(s_text, sizeof(s_text), "Pure ImGui window");
    }
    ImGui::SameLine();
    ImGui::Text("Count: %d", s_count);

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();

    if (s_demo) {
        ImGui::ShowDemoWindow(&s_demo);
    }
}
