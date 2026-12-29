/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <cmath>
#include <cstdio>
#include <ctime>

#include "imgui.h"

namespace ani::ui {

inline const char *monthName(int month) {
    static const char *names[12] = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December"
    };
    if (month < 0 || month > 11) {
        return "";
    }
    return names[month];
}

inline const char *weekdayName(int wday) {
    static const char *names[7] = {
        "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"
    };
    if (wday < 0 || wday > 6) {
        return "";
    }
    return names[wday];
}

inline void formatDigitalDate(const std::tm &t, char *out, std::size_t size) {
    std::snprintf(out, size, "%04d-%02d-%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
}

inline void formatDigitalTime(const std::tm &t, char *out, std::size_t size,
                              bool use24Hour = true) {
    if (use24Hour) {
        std::snprintf(out, size, "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
        return;
    }
    int hour = t.tm_hour % 12;
    if (hour == 0) {
        hour = 12;
    }
    std::snprintf(out, size, "%02d:%02d:%02d %s", hour, t.tm_min, t.tm_sec,
                  t.tm_hour >= 12 ? "PM" : "AM");
}

inline void analogClock(const char *id, const std::tm &t, float diameter = 200.0f,
                        ImU32 accent = IM_COL32(110, 190, 250, 255),
                        bool showAmPm = true) {
    const ImVec2 size(diameter, diameter);
    ImGui::InvisibleButton(id, size);
    const ImVec2 p0 = ImGui::GetItemRectMin();
    const ImVec2 p1 = ImGui::GetItemRectMax();
    const ImVec2 c((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
    const float r = diameter * 0.46f;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const float pi = 3.14159265358979323846f;

    draw->AddCircleFilled(c, r, IM_COL32(18, 24, 36, 255), 72);
    draw->AddCircle(c, r, IM_COL32(78, 104, 142, 255), 72, 2.0f);
    draw->AddCircle(c, r * 0.86f, IM_COL32(45, 60, 86, 255), 72, 1.0f);

    for (int i = 0; i < 60; ++i) {
        const float angle = (static_cast<float>(i) / 60.0f) * 2.0f * pi - pi * 0.5f;
        const float outer = r * 0.93f;
        const float inner = r * ((i % 5 == 0) ? 0.79f : 0.86f);
        const ImU32 color = (i % 5 == 0) ? IM_COL32(190, 210, 235, 255)
                                         : IM_COL32(75, 95, 125, 255);
        draw->AddLine(ImVec2(c.x + std::cos(angle) * inner, c.y + std::sin(angle) * inner),
                      ImVec2(c.x + std::cos(angle) * outer, c.y + std::sin(angle) * outer),
                      color, (i % 5 == 0) ? 2.0f : 1.0f);
    }

    for (int i = 1; i <= 12; ++i) {
        const float angle = (static_cast<float>(i) / 12.0f) * 2.0f * pi - pi * 0.5f;
        const float lr = r * 0.68f;
        char label[4];
        std::snprintf(label, sizeof(label), "%d", i);
        const ImVec2 ts = ImGui::CalcTextSize(label);
        draw->AddText(ImVec2(c.x + std::cos(angle) * lr - ts.x * 0.5f,
                             c.y + std::sin(angle) * lr - ts.y * 0.5f),
                      IM_COL32(210, 224, 242, 255), label);
    }

    const float hour_a = (static_cast<float>(t.tm_hour % 12) + t.tm_min / 60.0f) / 12.0f * 2.0f * pi - pi * 0.5f;
    const float min_a = (static_cast<float>(t.tm_min) + t.tm_sec / 60.0f) / 60.0f * 2.0f * pi - pi * 0.5f;
    const float sec_a = (static_cast<float>(t.tm_sec) / 60.0f) * 2.0f * pi - pi * 0.5f;

    draw->AddLine(c, ImVec2(c.x + std::cos(hour_a) * r * 0.42f, c.y + std::sin(hour_a) * r * 0.42f),
                  IM_COL32(238, 244, 252, 255), 5.0f);
    draw->AddLine(c, ImVec2(c.x + std::cos(min_a) * r * 0.62f, c.y + std::sin(min_a) * r * 0.62f),
                  IM_COL32(176, 208, 244, 255), 3.0f);
    draw->AddLine(ImVec2(c.x - std::cos(sec_a) * r * 0.12f, c.y - std::sin(sec_a) * r * 0.12f),
                  ImVec2(c.x + std::cos(sec_a) * r * 0.72f, c.y + std::sin(sec_a) * r * 0.72f),
                  accent, 1.5f);
    draw->AddCircleFilled(c, r * 0.055f, accent, 24);
    draw->AddCircleFilled(c, r * 0.022f, IM_COL32(18, 24, 36, 255), 16);
    if (showAmPm) {
        const char *ampm = t.tm_hour >= 12 ? "PM" : "AM";
        const ImVec2 ts = ImGui::CalcTextSize(ampm);
        draw->AddText(ImVec2(c.x - ts.x * 0.5f, c.y + r * 0.30f),
                      IM_COL32(176, 208, 244, 255), ampm);
    }
}

inline void analogDate(const char *id, const std::tm &t, float diameter = 200.0f,
                       ImU32 accent = IM_COL32(255, 176, 72, 255)) {
    const ImVec2 size(diameter, diameter);
    ImGui::InvisibleButton(id, size);
    const ImVec2 p0 = ImGui::GetItemRectMin();
    const ImVec2 p1 = ImGui::GetItemRectMax();
    const ImVec2 c((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
    const float r = diameter * 0.46f;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const float pi = 3.14159265358979323846f;

    draw->AddCircleFilled(c, r, IM_COL32(18, 24, 36, 255), 72);
    draw->AddCircle(c, r, IM_COL32(78, 104, 142, 255), 72, 2.0f);

    for (int day = 1; day <= 31; ++day) {
        const float angle = (static_cast<float>(day - 1) / 31.0f) * 2.0f * pi - pi * 0.5f;
        const bool active = day == t.tm_mday;
        const float outer = r * 0.93f;
        const float inner = r * (active ? 0.72f : 0.82f);
        if (active) {
            const ImVec2 dot(c.x + std::cos(angle) * r * 0.84f, c.y + std::sin(angle) * r * 0.84f);
            draw->AddCircleFilled(dot, r * 0.12f, accent, 20);
        }
        draw->AddLine(ImVec2(c.x + std::cos(angle) * inner, c.y + std::sin(angle) * inner),
                      ImVec2(c.x + std::cos(angle) * outer, c.y + std::sin(angle) * outer),
                      active ? accent : IM_COL32(75, 95, 125, 255), active ? 2.5f : 1.0f);
    }

    const float day_a = (static_cast<float>(t.tm_mday - 1) / 31.0f) * 2.0f * pi - pi * 0.5f;
    draw->AddLine(ImVec2(c.x + std::cos(day_a) * r * 0.30f, c.y + std::sin(day_a) * r * 0.30f),
                  ImVec2(c.x + std::cos(day_a) * r * 0.72f, c.y + std::sin(day_a) * r * 0.72f),
                  accent, 2.5f);

    char day[8];
    std::snprintf(day, sizeof(day), "%02d", t.tm_mday);
    const ImVec2 ds = ImGui::CalcTextSize(day);
    draw->AddText(ImVec2(c.x - ds.x * 0.5f, c.y - ds.y * 0.70f),
                  IM_COL32(244, 248, 255, 255), day);

    char month[16];
    std::snprintf(month, sizeof(month), "%s", monthName(t.tm_mon));
    const ImVec2 ms = ImGui::CalcTextSize(month);
    draw->AddText(ImVec2(c.x - ms.x * 0.5f, c.y + ds.y * 0.32f),
                  accent, month);

    char year[8];
    std::snprintf(year, sizeof(year), "%04d", t.tm_year + 1900);
    const ImVec2 ys = ImGui::CalcTextSize(year);
    draw->AddText(ImVec2(c.x - ys.x * 0.5f, c.y + ds.y * 0.32f + ms.y + 2.0f),
                  IM_COL32(160, 180, 208, 255), year);
}

inline void digitalDateTime(const char *id, const std::tm &t,
                            bool use24Hour = true) {
    ImGui::PushID(id);
    char date[16];
    char time[24];
    formatDigitalDate(t, date, sizeof(date));
    formatDigitalTime(t, time, sizeof(time), use24Hour);

    if (ImGui::BeginTable("digital", 2)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextDisabled("DATE");
        ImGui::TableSetColumnIndex(1);
        ImGui::TextDisabled("TIME");
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextUnformatted(date);
        ImGui::TableSetColumnIndex(1);
        ImGui::TextUnformatted(time);
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextDisabled("%s", weekdayName(t.tm_wday));
        ImGui::TableSetColumnIndex(1);
        ImGui::TextDisabled("%s %d, %d", monthName(t.tm_mon), t.tm_mday, t.tm_year + 1900);
        ImGui::EndTable();
    }
    ImGui::PopID();
}

inline std::tm localNow() {
    std::time_t now = std::time(nullptr);
    std::tm result{};
#if defined(_WIN32)
    localtime_s(&result, &now);
#else
    localtime_r(&now, &result);
#endif
    return result;
}

}
