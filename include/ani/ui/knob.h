/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include "imgui.h"
#include "imgui-knobs.h"

namespace ani::ui {

inline bool knob(const char *label, float *value, float v_min, float v_max,
                 float speed = 0.0f, const char *format = "%.3f",
                 ImGuiKnobVariant variant = ImGuiKnobVariant_Tick,
                 float size = 0.0f, ImGuiKnobFlags flags = 0, int steps = 10,
                 float angle_min = -1.0f, float angle_max = -1.0f) {
    return ImGuiKnobs::Knob(label, value, v_min, v_max, speed, format, variant,
                            size, flags, steps, angle_min, angle_max);
}

inline bool knobInt(const char *label, int *value, int v_min, int v_max,
                    float speed = 0.0f, const char *format = "%i",
                    ImGuiKnobVariant variant = ImGuiKnobVariant_Tick,
                    float size = 0.0f, ImGuiKnobFlags flags = 0, int steps = 10,
                    float angle_min = -1.0f, float angle_max = -1.0f) {
    return ImGuiKnobs::KnobInt(label, value, v_min, v_max, speed, format, variant,
                               size, flags, steps, angle_min, angle_max);
}

}
