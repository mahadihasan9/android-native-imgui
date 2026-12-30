/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ui.h"
#include "ani/ui/notify.h"

static bool s_aimbot = false;
static float s_fov = 120.0f;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(100, 140), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(720, 520), ImGuiCond_FirstUseEver);
    ImGui::Begin("Tabs");

    if (ImGui::BeginTabBar("main")) {
        if (ImGui::BeginTabItem("Visuals")) {
            ImGui::Checkbox("Draw boxes", &s_aimbot);
            ImGui::SliderFloat("FOV", &s_fov, 10.0f, 360.0f, "%.0f");
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Settings")) {
            ImGui::Text("Settings live here.");
            if (ImGui::Button("Notify")) {
                ani::notify("Settings tab", NotifyType::Info);
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("About")) {
            ImGui::Text("android-native-imgui");
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
