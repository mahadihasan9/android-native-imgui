/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include "imgui.h"
#include "imgui-wheels.h"

inline ImVec2 aniWheelDefaultSize(bool vertical) {
    const float height = ImGui::GetFrameHeight();
    if (vertical) {
        return ImVec2(height * 0.85f, height * 3.8f);
    }
    return ImVec2(height * 4.2f, height * 0.85f);
}

inline bool wheelFloat(const char *label, float *v, float v_min, float v_max,
                       ImVec2 size, const char *format = "%.2f",
                       float speed = 1.0f, bool invert_colors = false,
                       ImGuiWheels::WheelOrientation orientation = ImGuiWheels::Horizontal) {
    if (size.x <= 0.0f || size.y <= 0.0f) {
        size = aniWheelDefaultSize(orientation == ImGuiWheels::Vertical);
    }
    ImGui::PushID("ani_wheel");
    const bool changed = ImGuiWheels::WheelFloat(label, v, v_min, v_max, size, orientation,
                                                 format, speed, invert_colors);
    ImGui::PopID();
    return changed;
}

inline bool wheelFloat(const char *label, float *v, float v_min, float v_max,
                       const char *format = "%.2f", float speed = 1.0f,
                       bool invert_colors = false) {
    return wheelFloat(label, v, v_min, v_max, ImVec2(0.0f, 0.0f), format,
                      speed, invert_colors, ImGuiWheels::Horizontal);
}

inline bool wheelFloatHorizontal(const char *label, float *v, float v_min,
                                 float v_max, const char *format = "%.2f",
                                 float speed = 1.0f, bool invert_colors = false) {
    return wheelFloat(label, v, v_min, v_max, format, speed, invert_colors);
}

inline bool wheelFloatVertical(const char *label, float *v, float v_min,
                               float v_max, const char *format = "%.2f",
                               float speed = 1.0f, bool invert_colors = false) {
    return wheelFloat(label, v, v_min, v_max, ImVec2(0.0f, 0.0f), format,
                      speed, invert_colors, ImGuiWheels::Vertical);
}

inline bool wheelInt(const char *label, int *v, int v_min, int v_max,
                     ImVec2 size, const char *format = "%d",
                     float speed = 1.0f, bool invert_colors = false,
                     ImGuiWheels::WheelOrientation orientation = ImGuiWheels::Horizontal) {
    if (size.x <= 0.0f || size.y <= 0.0f) {
        size = aniWheelDefaultSize(orientation == ImGuiWheels::Vertical);
    }
    ImGui::PushID("ani_wheel");
    const bool changed = ImGuiWheels::WheelInt(label, v, v_min, v_max, size, orientation,
                                               format, speed, invert_colors);
    ImGui::PopID();
    return changed;
}

inline bool wheelInt(const char *label, int *v, int v_min, int v_max,
                     const char *format = "%d", float speed = 1.0f,
                     bool invert_colors = false) {
    return wheelInt(label, v, v_min, v_max, ImVec2(0.0f, 0.0f), format,
                    speed, invert_colors, ImGuiWheels::Horizontal);
}

inline bool wheelIntHorizontal(const char *label, int *v, int v_min, int v_max,
                               const char *format = "%d", float speed = 1.0f,
                               bool invert_colors = false) {
    return wheelInt(label, v, v_min, v_max, format, speed, invert_colors);
}

inline bool wheelIntVertical(const char *label, int *v, int v_min, int v_max,
                             const char *format = "%d", float speed = 1.0f,
                             bool invert_colors = false) {
    return wheelInt(label, v, v_min, v_max, ImVec2(0.0f, 0.0f), format,
                    speed, invert_colors, ImGuiWheels::Vertical);
}

namespace ani::ui {

inline ImVec2 aniWheelDefaultSize(bool vertical) {
    return ::aniWheelDefaultSize(vertical);
}

inline bool wheelFloat(const char *label, float *v, float v_min, float v_max,
                       ImVec2 size, const char *format = "%.2f",
                       float speed = 1.0f, bool invert_colors = false,
                       ImGuiWheels::WheelOrientation orientation = ImGuiWheels::Horizontal) {
    return ::wheelFloat(label, v, v_min, v_max, size, format, speed, invert_colors,
                        orientation);
}

inline bool wheelFloat(const char *label, float *v, float v_min, float v_max,
                       const char *format = "%.2f", float speed = 1.0f,
                       bool invert_colors = false) {
    return ::wheelFloat(label, v, v_min, v_max, format, speed, invert_colors);
}

inline bool wheelFloatHorizontal(const char *label, float *v, float v_min,
                                 float v_max, const char *format = "%.2f",
                                 float speed = 1.0f, bool invert_colors = false) {
    return ::wheelFloatHorizontal(label, v, v_min, v_max, format, speed,
                                  invert_colors);
}

inline bool wheelFloatVertical(const char *label, float *v, float v_min,
                               float v_max, const char *format = "%.2f",
                               float speed = 1.0f, bool invert_colors = false) {
    return ::wheelFloatVertical(label, v, v_min, v_max, format, speed,
                                invert_colors);
}

inline bool wheelInt(const char *label, int *v, int v_min, int v_max,
                     ImVec2 size, const char *format = "%d",
                     float speed = 1.0f, bool invert_colors = false,
                     ImGuiWheels::WheelOrientation orientation = ImGuiWheels::Horizontal) {
    return ::wheelInt(label, v, v_min, v_max, size, format, speed, invert_colors,
                      orientation);
}

inline bool wheelInt(const char *label, int *v, int v_min, int v_max,
                     const char *format = "%d", float speed = 1.0f,
                     bool invert_colors = false) {
    return ::wheelInt(label, v, v_min, v_max, format, speed, invert_colors);
}

inline bool wheelIntHorizontal(const char *label, int *v, int v_min, int v_max,
                               const char *format = "%d", float speed = 1.0f,
                               bool invert_colors = false) {
    return ::wheelIntHorizontal(label, v, v_min, v_max, format, speed,
                                invert_colors);
}

inline bool wheelIntVertical(const char *label, int *v, int v_min, int v_max,
                             const char *format = "%d", float speed = 1.0f,
                             bool invert_colors = false) {
    return ::wheelIntVertical(label, v, v_min, v_max, format, speed,
                              invert_colors);
}

}
