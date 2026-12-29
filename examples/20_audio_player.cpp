/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>
#include <string>

#include "ani/audio.h"
#include "ani/ui.h"
#include "ani/ui/filebrowser.h"

static char s_audio_path[256] = "Lana-Del-Rey.mp3";
static std::string s_active_path;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(60, 120), ImGuiCond_FirstUseEver);
    ImGui::Begin("Audio player");

    ImGui::Text("MP3 audio only (MediaCodec + OpenSL ES).");
    ImGui::TextDisabled("The audio window has Play/Pause, -10s, +10s and Audio ON/OFF.");
    ImGui::TextDisabled("CMake: embedded name or runtime path. AIDE: runtime path only.");
    ImGui::InputText("MP3 path", s_audio_path, sizeof(s_audio_path));
    ImGui::Text("Pick a runtime audio file");
    std::string picked;
    if (ani::ui::pickFile("Pick runtime audio", picked, ".mp3")) {
        std::snprintf(s_audio_path, sizeof(s_audio_path), "%s", picked.c_str());
    }

    if (ImGui::Button("Show audio")) {
        s_active_path = s_audio_path;
        showAudio(s_active_path.c_str());
    }
    ImGui::SameLine();
    if (ImGui::Button("Hide audio")) {
        if (!s_active_path.empty()) {
            hideAudio(s_active_path.c_str());
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Close audio")) {
        if (!s_active_path.empty()) {
            closeAudio(s_active_path.c_str());
        }
    }

    ImGui::Separator();
    ImGui::TextDisabled("Active: %s", s_active_path.empty() ? "(none)" : s_active_path.c_str());
    ImGui::TextDisabled("Visible: %s",
                        !s_active_path.empty() && audioVisible(s_active_path.c_str()) ? "yes" : "no");

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
