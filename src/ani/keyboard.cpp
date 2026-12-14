/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/keyboard.h"
#include "ani/internal.h"
#include "ani/ani.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <future>
#include <mutex>
#include <string>
#include <vector>

#include "font_awesome_5.h"

namespace ani {

namespace {

struct KeyRect {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    std::string label;
    int action = 0;
    int value = 0;
};

enum KeyAction {
    KeyChar = 0,
    KeyBackspace,
    KeyEnter,
    KeyShift,
    KeyLayout,
    KeySpace,
    KeyLeft,
    KeyRight,
    KeyPaste
};

const char *kLettersLower[3][10] = {
    {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", ""},
    {"z", "x", "c", "v", "b", "n", "m", "", "", ""}
};

const char *kLettersUpper[3][10] = {
    {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P"},
    {"A", "S", "D", "F", "G", "H", "J", "K", "L", ""},
    {"Z", "X", "C", "V", "B", "N", "M", "", "", ""}
};

const char *kSymbolsNormal[3][10] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
    {"-", "/", ":", ";", "(", ")", "$", "&", "@", "\""},
    {"[", "]", "{", "}", "<", ">", "?", "!", "#", "%"}
};

const char *kSymbolsShifted[3][10] = {
    {"!", "@", "#", "$", "%", "^", "&", "*", "(", ")"},
    {"_", "?", ",", ".", "+", "=", "~", "`", "|", "\\"},
    {"{", "}", "[", "]", ",", ".", "/", "?", "#", "%"}
};

std::vector<KeyRect> s_keys;
HitRect s_area;
std::mutex s_area_mutex;
bool s_shift = false;
bool s_symbols = false;
float s_press_x = -1.0f;
float s_press_y = -1.0f;
bool s_has_press = false;
bool s_touch_down = false;
std::chrono::steady_clock::time_point s_backspace_hold_started;
std::chrono::steady_clock::time_point s_backspace_repeat_last;
bool s_backspace_holding = false;
bool s_clipboard_popup_open = false;
bool s_clipboard_loading = false;
std::future<std::string> s_clipboard_future;
std::string s_clipboard_text;
std::string s_clipboard_selected;
ImGuiID s_clipboard_active_id = 0;
ImGuiWindow *s_clipboard_active_window = nullptr;
ImGuiInputTextState *s_clipboard_input_state = nullptr;

void queueKey(ImGuiKey key) {
    ImGuiIO &io = ImGui::GetIO();
    io.AddKeyEvent(key, true);
    io.AddKeyEvent(key, false);
}

void addKey(std::vector<KeyRect> &keys, float x, float y, float w, float h,
            const std::string &label, int action, int value = 0) {
    KeyRect key;
    key.x0 = x;
    key.y0 = y;
    key.x1 = x + w;
    key.y1 = y + h;
    key.label = label;
    key.action = action;
    key.value = value;
    keys.push_back(key);
}

void perform(int action, const std::string &label) {
    ImGuiIO &io = ImGui::GetIO();
    switch (action) {
        case KeyChar:
            io.AddInputCharactersUTF8(label.c_str());
            s_shift = false;
            break;
        case KeyBackspace:
            queueKey(ImGuiKey_Backspace);
            break;
        case KeyEnter:
            queueKey(ImGuiKey_Enter);
            break;
        case KeyLeft:
            queueKey(ImGuiKey_LeftArrow);
            break;
        case KeyRight:
            queueKey(ImGuiKey_RightArrow);
            break;
        case KeyPaste:
            s_clipboard_active_id = ImGui::GetActiveID();
            s_clipboard_active_window = ImGui::GetCurrentContext()->ActiveIdWindow;
            s_clipboard_input_state = s_clipboard_active_id != 0
                ? ImGui::GetInputTextState(s_clipboard_active_id)
                : nullptr;
            s_clipboard_loading = true;
            s_clipboard_future = std::async(std::launch::async, ::readClipboard);
            break;
        case KeySpace:
            io.AddInputCharactersUTF8(" ");
            break;
        case KeyShift:
            s_shift = !s_shift;
            break;
        case KeyLayout:
            s_symbols = !s_symbols;
            s_shift = false;
            break;
        default:
            break;
    }
}

void buildLayout(float width, float height) {
    s_keys.clear();

    float scale = std::clamp(std::min(g_display.width, g_display.height) / 1080.0f, 0.55f, 2.5f);
    float pad = 8.0f * scale;
    float gap = 6.0f * scale;
    float row_height = std::clamp(height / 7.5f, 42.0f * scale, 96.0f * scale);
    float area_height = row_height * 4.0f + gap * 3.0f + pad * 2.0f;
    float top = height - area_height;
    float unit = (width - pad * 2.0f - gap * 9.0f) / 10.0f;

    const char *(*rows)[10] = kLettersLower;
    if (s_symbols) {
        rows = s_shift ? kSymbolsShifted : kSymbolsNormal;
    } else if (s_shift) {
        rows = kLettersUpper;
    }

    for (int row = 0; row < 3; ++row) {
        float y = top + pad + row * (row_height + gap);
        int count = 0;
        for (int i = 0; i < 10; ++i) {
            if (rows[row][i][0] != '\0') {
                ++count;
            }
        }
        float total = count * unit + (count - 1) * gap;
        float x = (width - total) * 0.5f;
        for (int i = 0; i < 10; ++i) {
            if (rows[row][i][0] == '\0') {
                continue;
            }
            addKey(s_keys, x, y, unit, row_height, rows[row][i], KeyChar);
            x += unit + gap;
        }
    }

    float y = top + pad + 3.0f * (row_height + gap);
    float wide = unit * 1.5f + gap * 0.5f;
    addKey(s_keys, pad, y, wide, row_height, "?123", KeyLayout);

    float enter_x = width - pad - wide;
    addKey(s_keys, enter_x, y, wide, row_height, "Enter", KeyEnter);

    float back_x = enter_x - gap - wide;
    addKey(s_keys, back_x, y, wide, row_height, ICON_FA_BACKSPACE, KeyBackspace);

    float arrow = std::max(unit * 0.8f, wide * 0.62f);
    float left_x = pad + wide + gap;
    addKey(s_keys, left_x, y, arrow, row_height, "<", KeyLeft);
    float right_x = left_x + arrow + gap;
    addKey(s_keys, right_x, y, arrow, row_height, ">", KeyRight);

    float paste_w = std::max(unit, arrow * 1.35f);
    float paste_x = right_x + arrow + gap;
    addKey(s_keys, paste_x, y, paste_w, row_height, "Paste", KeyPaste);

    float space_x = paste_x + paste_w + gap;
    float space_w = back_x - gap - space_x;
    if (space_w > unit) {
        addKey(s_keys, space_x, y, space_w, row_height, "space", KeySpace);
    }

    std::lock_guard<std::mutex> lock(s_area_mutex);
    s_area.x0 = 0.0f;
    s_area.y0 = top;
    s_area.x1 = width;
    s_area.y1 = height;
}

}

void keyboardTap(float x, float y) {
    s_press_x = x;
    s_press_y = y;
    s_has_press = true;
    s_touch_down = true;
}

void keyboardMove(float x, float y) {
    s_press_x = x;
    s_press_y = y;
}

void keyboardRelease() {
    s_touch_down = false;
    s_backspace_holding = false;
}

bool isPointOnKeyboard(float x, float y) {
    std::lock_guard<std::mutex> lock(s_area_mutex);
    return x >= s_area.x0 && x <= s_area.x1 && y >= s_area.y0 && y <= s_area.y1;
}

void virtualKeyboard() {
    ImGuiIO &io = ImGui::GetIO();
    if (!io.WantTextInput && !s_clipboard_popup_open) {
        {
            std::lock_guard<std::mutex> lock(s_area_mutex);
            s_area = HitRect{};
        }
        s_has_press = false;
        s_touch_down = false;
        s_backspace_holding = false;
        return;
    }

    if (s_clipboard_loading && s_clipboard_future.valid() &&
        s_clipboard_future.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
        s_clipboard_text = s_clipboard_future.get();
        s_clipboard_selected = s_clipboard_text;
        s_clipboard_loading = false;
        s_clipboard_popup_open = true;
    }

    float width = static_cast<float>(g_display.width);
    float height = static_cast<float>(g_display.height);
    float scale = std::clamp(std::min(width, height) / 1080.0f, 0.55f, 2.5f);
    buildLayout(width, height);

    bool pressed = s_has_press;
    float press_x = s_press_x;
    float press_y = s_press_y;
    s_has_press = false;

    ImDrawList *draw = ImGui::GetForegroundDrawList();
    ImU32 background = IM_COL32(10, 13, 20, 246);
    ImU32 border = IM_COL32(52, 68, 96, 255);
    ImU32 key_bg = IM_COL32(30, 40, 58, 255);
    ImU32 key_active = IM_COL32(66, 112, 160, 255);
    ImU32 text_color = IM_COL32(236, 242, 250, 255);
    ImU32 accent = IM_COL32(110, 190, 250, 255);

    draw->AddRectFilled(ImVec2(s_area.x0, s_area.y0), ImVec2(s_area.x1, s_area.y1), background);
    draw->AddLine(ImVec2(s_area.x0, s_area.y0), ImVec2(s_area.x1, s_area.y0), border, 2.0f);

    float rounding = 8.0f * scale;
    for (const auto &key : s_keys) {
        bool hot = (pressed || s_touch_down) && press_x >= key.x0 && press_x <= key.x1 &&
                   press_y >= key.y0 && press_y <= key.y1;
        ImU32 fill = hot ? key_active : key_bg;
        if ((key.action == KeyShift && s_shift) || (key.action == KeyLayout && s_symbols)) {
            fill = key_active;
        }
        draw->AddRectFilled(ImVec2(key.x0, key.y0), ImVec2(key.x1, key.y1), fill, rounding);
        draw->AddRect(ImVec2(key.x0, key.y0), ImVec2(key.x1, key.y1), border, rounding, 0, 1.0f);

        if (!key.label.empty()) {
            ImVec2 size = ImGui::CalcTextSize(key.label.c_str());
            float fit = std::min(1.0f, (key.x1 - key.x0 - 10.0f * scale) / std::max(1.0f, size.x));
            float tx = key.x0 + ((key.x1 - key.x0) - size.x * fit) * 0.5f;
            float ty = key.y0 + ((key.y1 - key.y0) - size.y * fit) * 0.5f;
            ImU32 color = (key.action == KeyEnter) ? accent : text_color;
            draw->AddText(ImGui::GetFont(), ImGui::GetFontSize() * fit, ImVec2(tx, ty), color,
                          key.label.c_str());
        }
    }

    if (pressed) {
        for (const auto &key : s_keys) {
            if (press_x >= key.x0 && press_x <= key.x1 && press_y >= key.y0 && press_y <= key.y1) {
                perform(key.action, key.label);
                if (key.action == KeyBackspace) {
                    s_backspace_holding = true;
                    s_backspace_hold_started = std::chrono::steady_clock::now();
                    s_backspace_repeat_last = s_backspace_hold_started;
                }
                break;
            }
        }
    }

    if (s_clipboard_popup_open) {
        ImVec2 popup_size(std::min(width - 40.0f, 620.0f), std::min(height - 60.0f, 520.0f));
        ImGui::SetNextWindowPos(ImVec2(width * 0.5f, height * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(popup_size, ImGuiCond_Always);
        ImGui::OpenPopup("Clipboard");

        if (ImGui::BeginPopupModal("Clipboard", nullptr, ImGuiWindowFlags_NoCollapse)) {
            ImGui::TextUnformatted("Select copied text, or paste the full clipboard:");

            if (s_clipboard_text.empty()) {
                ImGui::TextDisabled("Clipboard is empty.");
            } else {
                ImGui::BeginChild("ClipboardText", ImVec2(popup_size.x - 36.0f, popup_size.y - 180.0f * scale), true);
                if (ImGui::Selectable("[Paste full clipboard]", s_clipboard_selected == s_clipboard_text)) {
                    s_clipboard_selected = s_clipboard_text;
                }
                ImGui::Separator();

                size_t line_start = 0;
                while (line_start <= s_clipboard_text.size()) {
                    size_t line_end = s_clipboard_text.find('\n', line_start);
                    if (line_end == std::string::npos) {
                        line_end = s_clipboard_text.size();
                    }
                    std::string line = s_clipboard_text.substr(line_start, line_end - line_start);
                    if (line.empty()) {
                        line = " ";
                    }
                    if (ImGui::Selectable(line.c_str(), s_clipboard_selected == s_clipboard_text.substr(line_start, line_end - line_start))) {
                        s_clipboard_selected = s_clipboard_text.substr(line_start, line_end - line_start);
                    }
                    if (line_end == s_clipboard_text.size()) {
                        break;
                    }
                    line_start = line_end + 1;
                }
                ImGui::EndChild();

                if (ImGui::Button("Paste", ImVec2(180.0f * scale, 58.0f * scale))) {
                    if (!s_clipboard_selected.empty()) {
                        if (s_clipboard_active_id != 0) {
                            ImGui::SetActiveID(s_clipboard_active_id, s_clipboard_active_window);
                        }
                        io.WantTextInput = true;
                        ImGuiInputTextState *state = s_clipboard_input_state;
                        if (!state) {
                            state = s_clipboard_active_id != 0
                                ? ImGui::GetInputTextState(s_clipboard_active_id)
                                : nullptr;
                        }
                        if (state) {
                            for (unsigned char c : s_clipboard_selected) {
                                state->OnCharPressed(static_cast<unsigned int>(c));
                            }
                            state->EditedThisFrame = true;
                            state->EditedBefore = true;
                            state->WantReloadUserBuf = true;
                        } else {
                            io.AddInputCharactersUTF8(s_clipboard_selected.c_str());
                        }
                        notify("Clipboard text pasted successfully", 0, 1800);
                        s_clipboard_selected.clear();
                        s_clipboard_popup_open = false;
                        ImGui::CloseCurrentPopup();
                    } else {
                        notify("Clipboard text is empty", 2, 1800);
                    }
                }
                ImGui::SameLine();
            }

            if (ImGui::Button("Close", ImVec2(180.0f * scale, 58.0f * scale))) {
                if (s_clipboard_active_id != 0) {
                    ImGui::SetActiveID(s_clipboard_active_id, s_clipboard_active_window);
                }
                io.WantTextInput = true;
                s_clipboard_popup_open = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

    if (!s_clipboard_popup_open && s_clipboard_active_id != 0) {
        ImGui::SetActiveID(s_clipboard_active_id, s_clipboard_active_window);
        io.WantTextInput = true;
        s_clipboard_active_id = 0;
        s_clipboard_active_window = nullptr;
        s_clipboard_input_state = nullptr;
    }

    if (s_clipboard_popup_open) {
        io.WantTextInput = true;
    }

    if (s_touch_down && s_backspace_holding) {
        bool on_backspace = false;
        for (const auto &key : s_keys) {
            if (key.action == KeyBackspace && press_x >= key.x0 && press_x <= key.x1 &&
                press_y >= key.y0 && press_y <= key.y1) {
                on_backspace = true;
                break;
            }
        }
        if (!on_backspace) {
            s_backspace_holding = false;
        } else {
            auto now = std::chrono::steady_clock::now();
            auto held = std::chrono::duration_cast<std::chrono::milliseconds>(now - s_backspace_hold_started).count();
            auto since_repeat = std::chrono::duration_cast<std::chrono::milliseconds>(now - s_backspace_repeat_last).count();
            if (held >= 450 && since_repeat >= 35) {
                queueKey(ImGuiKey_Backspace);
                s_backspace_repeat_last = now;
            }
        }
    }
}

}
