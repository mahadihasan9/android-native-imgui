/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include "imgui.h"
#include "imgui_toggle.h"

namespace ani::ui {

inline bool toggle(const char *label, bool *v, const ImVec2 &size = ImVec2()) {
    return ImGui::Toggle(label, v, size);
}

inline bool toggle(const char *label, bool *v, ImGuiToggleFlags flags,
                   const ImVec2 &size = ImVec2()) {
    return ImGui::Toggle(label, v, flags, size);
}

inline bool toggle(const char *label, bool *v, ImGuiToggleFlags flags,
                   float animation_duration, const ImVec2 &size = ImVec2()) {
    return ImGui::Toggle(label, v, flags, animation_duration, size);
}

inline bool toggle(const char *label, bool *v, ImGuiToggleFlags flags,
                   float frame_rounding, float knob_rounding,
                   const ImVec2 &size = ImVec2()) {
    return ImGui::Toggle(label, v, flags, frame_rounding, knob_rounding, size);
}

inline bool toggle(const char *label, bool *v, ImGuiToggleFlags flags,
                   float animation_duration, float frame_rounding,
                   float knob_rounding, const ImVec2 &size = ImVec2()) {
    return ImGui::Toggle(label, v, flags, animation_duration, frame_rounding,
                         knob_rounding, size);
}

inline bool toggle(const char *label, bool *v, const ImGuiToggleConfig &config) {
    return ImGui::Toggle(label, v, config);
}

}
