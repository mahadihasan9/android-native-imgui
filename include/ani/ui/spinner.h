/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include "imgui.h"
#include "imspinner.h"
#include "imspinner_bars.h"
#include "imspinner_dots.h"
#include "imspinner_shapes.h"
#include "imspinner_text.h"
#include "imspinner_compat.h"

namespace ani::ui {

using namespace ImSpinner;

enum class SpinnerType {
    Rainbow,
    Ang,
    Angle,
    Dots,
    VDots,
    BounceBall,
    Eclipse,
    Pulsar,
    IngYang,
    BarChartSine,
    BounceDots,
    FadeBars,
    Morph,
    Filling,
    Clock,
    Wiper
};

inline ImColor spinnerBackground(const ImColor &color) {
    return ImColor(color.Value.x, color.Value.y, color.Value.z, color.Value.w * 0.25f);
}

inline void spinner(const char *label, SpinnerType type = SpinnerType::Ang,
                    const ImColor &color = ImColor(1.0f, 1.0f, 1.0f, 1.0f),
                    const bool *active = nullptr, float radius = 16.0f,
                    float thickness = 3.0f, float speed = 2.8f) {
    if (active && !*active) {
        return;
    }
    const char *id = (label && *label) ? label : "##spinner";
    const float r = radius > 0.0f ? radius : 16.0f;
    const float t = thickness > 0.0f ? thickness : 3.0f;
    const float s = speed > 0.0f ? speed : 2.8f;
    const ImColor bg = spinnerBackground(color);
    switch (type) {
    case SpinnerType::Rainbow:
        ImSpinner::SpinnerRainbow(id, r, t, color, s);
        break;
    case SpinnerType::Ang:
    case SpinnerType::Angle:
        ImSpinner::SpinnerAng(id, r, t, color, bg, s);
        break;
    case SpinnerType::Dots:
        ImSpinner::SpinnerDots(id, nullptr, r, t, color, s);
        break;
    case SpinnerType::VDots:
        ImSpinner::SpinnerVDots(id, r, t, color, bg, s);
        break;
    case SpinnerType::BounceBall:
        ImSpinner::SpinnerBounceBall(id, r, t, color, s);
        break;
    case SpinnerType::Eclipse:
        ImSpinner::SpinnerAngEclipse(id, r, t, color, s);
        break;
    case SpinnerType::Pulsar:
        ImSpinner::SpinnerPulsar(id, r, t, bg, s);
        break;
    case SpinnerType::IngYang:
        ImSpinner::SpinnerIngYang(id, r, t, false, 0.0f, bg, color, s);
        break;
    case SpinnerType::BarChartSine:
        ImSpinner::SpinnerBarChartSine(id, r, t, color, s, 5);
        break;
    case SpinnerType::BounceDots:
        ImSpinner::SpinnerBounceDots(id, r, t, color, s, 3);
        break;
    case SpinnerType::FadeBars:
        ImSpinner::SpinnerFadeBars(id, r, color, s, 3);
        break;
    case SpinnerType::Morph:
        ImSpinner::SpinnerMorphShape(id, r, t, color, s);
        break;
    case SpinnerType::Filling:
        ImSpinner::SpinnerFilling(id, r, t, color, bg, s);
        break;
    case SpinnerType::Clock:
        ImSpinner::SpinnerClock(id, r, t, color, bg, s);
        break;
    case SpinnerType::Wiper:
        ImSpinner::SpinnerWiperArrow(id, r, t, color, s);
        break;
    }
}

inline bool loading(const char *label, bool active, const char *text = nullptr,
                    const ImColor &color = ImColor(1.0f, 1.0f, 1.0f, 1.0f),
                    float radius = 16.0f, float thickness = 3.0f,
                    float speed = 2.8f) {
    if (!active) {
        return false;
    }
    const char *caption = text ? text : (label ? label : "Loading...");
    ImGui::PushID(label ? label : caption);
    spinner("##spinner", SpinnerType::Ang, color, nullptr, radius, thickness, speed);
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(caption);
    ImGui::PopID();
    return true;
}

inline bool loading(const char *label, const bool *active, const char *text = nullptr,
                    const ImColor &color = ImColor(1.0f, 1.0f, 1.0f, 1.0f),
                    float radius = 16.0f, float thickness = 3.0f,
                    float speed = 2.8f) {
    return loading(label, active && *active, text, color, radius, thickness, speed);
}

}
