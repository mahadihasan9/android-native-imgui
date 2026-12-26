/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/font.h"
#include "ani/ui.h"

#include <algorithm>
#include <cstring>
#include <string>

static int s_language = 0;
static char s_font_name[64] = "myfont";
static std::string s_status = "Runtime names resolve from FontList.txt and assets/fonts.";
static ImFont *s_custom_font = nullptr;

static const char *kLanguages[] = {
    "Latin / Cyrillic / Turkish",
    "Bangla",
    "Hindi / Devanagari",
    "Arabic",
    "Urdu",
    "Chinese",
    "Japanese",
    "Korean",
};

static const char *kAliases[] = {
    "latin",
    "bangla",
    "hindi",
    "arabic",
    "urdu",
    "chinese",
    "japanese",
    "korean",
};

static const char *kSamples[] = {
    "Hello, world! Türkçe: Merhaba dünya. Русский: Привет, мир!",
    "বাংলা: হ্যালো বিশ্ব!",
    "हिन्दी: नमस्ते दुनिया!",
    "العربية: مرحبا بالعالم",
    "اردو: ہیلو دنیا",
    "中文: 你好，世界！",
    "日本語: こんにちは世界！",
    "한국어: 안녕하세요 세계!",
};

static ImFont *languageFont(int index) {
    switch (index) {
    case 0:
        return ani::font::get("latin");
    case 1:
        return ani::font::get("bangla");
    case 2:
        return ani::font::get("hindi");
    case 3:
        return ani::font::get("arabic");
    case 4:
        return ani::font::get("urdu");
    case 5:
        return ani::font::get("chinese");
    case 6:
        return ani::font::get("japanese");
    case 7:
        return ani::font::get("korean");
    default:
        return nullptr;
    }
}

void ui_main() {
    ani::font::init();

    ImVec2 display = ImGui::GetIO().DisplaySize;
    float width = std::max(280.0f, std::min(display.x - 24.0f, 860.0f));
    float height = std::max(280.0f, std::min(display.y - 96.0f, 920.0f));
    ImGui::SetNextWindowPos(ImVec2(std::max(8.0f, (display.x - width) * 0.5f), 64.0f),
                            ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_FirstUseEver);
    ImGui::Begin("Fonts and languages");

    ImGui::TextWrapped("CMake embeds literal ani::font::get(...) names; AIDE loads FontList.txt and "
                       "assets/fonts/ from the project root at runtime.");
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("Built-in aliases: latin, bangla, hindi, arabic, urdu, cjk, japanese, korean, chinese.");
    ImGui::PopStyleColor();

    if (ImGui::BeginCombo("Language", kLanguages[s_language])) {
        for (int i = 0; i < 8; ++i) {
            bool selected = i == s_language;
            if (ImGui::Selectable(kLanguages[i], selected)) {
                s_language = i;
            }
            if (selected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Text("Alias: %s", kAliases[s_language]);
    ImGui::TextWrapped("HarfBuzz shapes OpenType conjuncts, ligatures and marks, and bidi orders "
                       "mixed left-to-right and right-to-left text before ImGui draws it.");

    ImGui::Separator();
    ImFont *font = languageFont(s_language);
    if (font) {
        ImGui::Text("Loaded: %s", kLanguages[s_language]);
        ImGui::PushFont(font, 0.0f);
        ImGui::TextWrapped("%s", kSamples[s_language]);
        ImGui::PopFont();
    } else {
        ImGui::Text("Font unavailable: %s", kLanguages[s_language]);
        ImGui::TextDisabled("Check FontList.txt and assets/fonts/ in the project root.");
    }

    ImGui::Separator();
    ImGui::Text("Shaping preview");
    for (int i = 1; i <= 4; ++i) {
        ImFont *preview = languageFont(i);
        if (!preview) {
            continue;
        }
        ImGui::PushFont(preview, 0.0f);
        ImGui::TextWrapped("%s", kSamples[i]);
        ImGui::PopFont();
    }
    ImFont *mixed = languageFont(4);
    if (mixed) {
        ImGui::PushFont(mixed, 0.0f);
        ImGui::TextWrapped("اردو 12345، اور 67 ساتھ میں");
        ImGui::PopFont();
    }

    ImGui::Separator();
    ImGui::Text("Runtime font lookup");
    ImGui::TextWrapped("Type a font name from FontList.txt, a file name, or a path.");
    ImGui::InputText("Font name", s_font_name, sizeof(s_font_name));
    if (ImGui::Button("Load runtime font")) {
        s_custom_font = ani::font::get(s_font_name);
        if (s_custom_font) {
            s_status = "Loaded runtime font: ";
            s_status += s_font_name;
        } else {
            s_status = "Runtime font not found: ";
            s_status += s_font_name;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset")) {
        s_custom_font = nullptr;
        s_status = "Runtime names resolve from FontList.txt and assets/fonts.";
    }
    if (s_custom_font) {
        ImGui::PushFont(s_custom_font, 0.0f);
        ImGui::TextWrapped("Custom font sample: Aa Bb Cc 0123456789");
        ImGui::PopFont();
    }
    ImGui::TextWrapped("%s", s_status.c_str());

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();
}
