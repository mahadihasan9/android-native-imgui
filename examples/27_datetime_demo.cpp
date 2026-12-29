/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>
#include <ctime>
#include <string>

#include "ani/ui.h"
#include "ani/ui/datepicker.h"
#include "ani/ui/datepicker_emarti.h"
#include "ani/ui/datetime.h"
#include "ani/ui/toggle.h"

static std::tm s_when = ani::ui::localNow();
static bool s_live = true;
static bool s_ampm = true;
static ani::ui::DatePicker s_emarti("2026-12-29", 1);

void ui_main() {
    if (s_live) {
        s_when = ani::ui::localNow();
    }

    ImGui::SetNextWindowPos(ImVec2(40, 90), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(660, 900), ImGuiCond_FirstUseEver);
    ImGui::Begin("Date and time");

    ImGui::TextWrapped("Analog clock and analog date dial combined with digital date/time and two date picker libraries.");
    ImGui::Checkbox("Live clock", &s_live);
    ImGui::SameLine();
    if (ImGui::Button("Now")) {
        s_when = ani::ui::localNow();
        s_live = true;
    }
    ImGui::SameLine();
    ani::ui::toggle("AM/PM", &s_ampm);
    ImGui::Separator();

    if (ImGui::BeginTable("analog", 2, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextDisabled("ANALOG CLOCK");
        ani::ui::analogClock("clock", s_when, 230.0f,
                             IM_COL32(110, 190, 250, 255), s_ampm);
        ImGui::TableSetColumnIndex(1);
        ImGui::TextDisabled("ANALOG DATE");
        ani::ui::analogDate("date", s_when, 230.0f);
        ImGui::EndTable();
    }

    ImGui::Separator();
    ImGui::TextDisabled("DIGITAL DATE / TIME");
    ani::ui::digitalDateTime("digital", s_when, !s_ampm);
    char date[16];
    char time[24];
    ani::ui::formatDigitalDate(s_when, date, sizeof(date));
    ani::ui::formatDigitalTime(s_when, time, sizeof(time), !s_ampm);
    ImGui::Text("%s  %s", date, time);
    ImGui::TextDisabled("%s, %s %d, %d", ani::ui::weekdayName(s_when.tm_wday),
                        ani::ui::monthName(s_when.tm_mon), s_when.tm_mday,
                        s_when.tm_year + 1900);

    ImGui::Separator();
    ImGui::TextDisabled("DATE PICKER - ImGuiDatePicker");
    if (ani::ui::datePicker("##Calendar date", s_when, true)) {
        s_live = false;
    }
    if (!s_live) {
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderInt("Hour", &s_when.tm_hour, 0, 23);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderInt("Minute", &s_when.tm_min, 0, 59);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(180.0f);
        ImGui::SliderInt("Second", &s_when.tm_sec, 0, 59);
    } else {
        ImGui::TextDisabled("Time follows the system clock; pick a date or press Now to edit.");
    }

    ImGui::Separator();
    ImGui::TextDisabled("DATE PICKER - emarti DatePicker");
    s_emarti.Show();
    ImGui::SameLine();
    ImGui::Text("Selected: %s", s_emarti.GetDate().c_str());
    ImGui::TextDisabled("Selected date: %s", date);

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();
}
