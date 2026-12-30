/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>

#include "ani/ui.h"
#include "ani/volume.h"

static int s_volume = 50;
static bool s_loaded = false;
static char s_status[96] = "Volume not loaded";

void ui_main() {
    if (!s_loaded) {
        s_loaded = true;
        int current = ani::getVolume();
        if (current > 0) {
            s_volume = current;
            std::snprintf(s_status, sizeof(s_status), "System volume: %d%%", current);
        }
    }

    ImGui::SetNextWindowPos(ImVec2(60, 120), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(480, 260), ImGuiCond_FirstUseEver);
    ImGui::Begin("System volume");

    ImGui::TextDisabled("Media stream volume (%d-%d)", ani::kMinVolume, ani::kMaxVolume);
    if (ImGui::SliderInt("Volume", &s_volume, ani::kMinVolume, ani::kMaxVolume, "%d%%")) {
        if (ani::setVolume(s_volume)) {
            std::snprintf(s_status, sizeof(s_status), "Volume set to %d%%", s_volume);
        } else {
            std::snprintf(s_status, sizeof(s_status), "Failed to set volume");
        }
    }
    if (ImGui::Button("Refresh")) {
        int current = ani::getVolume();
        if (current > 0) {
            s_volume = current;
            std::snprintf(s_status, sizeof(s_status), "System volume: %d%%", current);
        } else {
            std::snprintf(s_status, sizeof(s_status), "Failed to read volume");
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Set")) {
        if (ani::setVolume(s_volume)) {
            std::snprintf(s_status, sizeof(s_status), "Volume set to %d%%", s_volume);
        } else {
            std::snprintf(s_status, sizeof(s_status), "Failed to set volume");
        }
    }
    ImGui::TextWrapped("%s", s_status);

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();
}
