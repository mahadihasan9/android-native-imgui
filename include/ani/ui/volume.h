/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include "imgui.h"

namespace ani::ui {

inline float clampVolume(float value) {
    if (value < 0.0f) {
        return 0.0f;
    }
    if (value > 1.0f) {
        return 1.0f;
    }
    return value;
}

inline bool volumeSlider(const char *label, float *volume, float width = 0.0f) {
    if (!volume) {
        return false;
    }
    float current = clampVolume(*volume);
    int percent = static_cast<int>(current * 100.0f + 0.5f);
    if (width > 0.0f) {
        ImGui::SetNextItemWidth(width);
    }
    if (!ImGui::SliderInt(label, &percent, 0, 100, "%d%%")) {
        if (current != *volume) {
            *volume = current;
            return true;
        }
        return false;
    }
    *volume = clampVolume(static_cast<float>(percent) / 100.0f);
    return true;
}

inline bool volumeControl(const char *label, float *volume, float step = 0.05f,
                          float width = 140.0f) {
    if (!volume) {
        return false;
    }
    if (step <= 0.0f) {
        step = 0.05f;
    }
    ImGui::PushID(label ? label : "##volume");
    if (label && *label) {
        ImGui::TextUnformatted(label);
        ImGui::SameLine();
    }
    bool changed = false;
    if (ImGui::Button("-")) {
        *volume = clampVolume(*volume - step);
        changed = true;
    }
    ImGui::SameLine();
    if (volumeSlider("##slider", volume, width)) {
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("+")) {
        *volume = clampVolume(*volume + step);
        changed = true;
    }
    ImGui::PopID();
    return changed;
}

}

