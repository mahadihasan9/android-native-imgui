/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <ctime>
#include <string>

#include "imgui.h"
#include "ImGuiDatePicker.hpp"

namespace ani::ui {

using ::ImGui::DatePickerEx;

inline bool datePicker(const std::string &label, std::tm &date,
                       bool clampToBorder = false,
                       float itemSpacing = 130.0f) {
    return ImGui::DatePicker(label, date, clampToBorder, itemSpacing);
}

inline bool datePickerEx(const std::string &label, std::tm &date,
                         ImFont *altFont, bool clampToBorder = false,
                         float itemSpacing = 130.0f) {
    return ImGui::DatePickerEx(label, date, altFont, clampToBorder, itemSpacing);
}

}
