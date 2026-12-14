/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ani.h"

#include <cstdio>

static char s_single[128] = "";
static char s_multi[1024] = "line one\nline two\n";
static int s_number = 0;
static float s_float = 0.0f;
static std::string s_clipboard;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(90, 130), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(760, 620), ImGuiCond_FirstUseEver);
    ImGui::Begin("Keyboard input");

    ImGui::TextWrapped("Tap a field to open the on-screen keyboard. The keyboard button "
                       "?123 switches between letters and symbols.");

    ImGui::InputText("Single", s_single, sizeof(s_single));
    if (ImGui::Button("Read clipboard")) {
        s_clipboard = readClipboard();
    }
    ImGui::SameLine();
    if (ImGui::Button("Paste into Single")) {
        if (pasteClipboard(s_clipboard)) {
            std::snprintf(s_single, sizeof(s_single), "%s", s_clipboard.c_str());
        }
    }
    ImGui::Text("Clipboard: %s", s_clipboard.empty() ? "(empty)" : s_clipboard.c_str());
    ImGui::InputInt("Number", &s_number);
    ImGui::InputFloat("Float", &s_float, 0.1f, 1.0f, "%.2f");
    ImGui::InputTextMultiline("Multi", s_multi, sizeof(s_multi), ImVec2(-1, ImGui::GetFontSize() * 8.0f));

    ImGui::End();
}
