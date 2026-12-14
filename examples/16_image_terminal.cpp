/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>
#include <string>
#include <vector>

#include "ani/ani.h"

static bool s_show_png = true;
static bool s_show_jpg = true;
static char s_text[128] = "hello terminal";
static std::vector<std::string> s_lines;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(40, 110), ImGuiCond_FirstUseEver);
    ImGui::Begin("Image + terminal");

    ImGui::Text("PNG and JPG are embedded at build time.");
    ImGui::TextDisabled("showImage(path, height, width) never reads the file at runtime.");

    ImGui::Checkbox("PNG", &s_show_png);
    ImGui::SameLine();
    ImGui::Checkbox("JPG", &s_show_jpg);
    ImGui::SameLine();
    if (ImGui::Button("Show both")) {
        s_show_png = true;
        s_show_jpg = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Hide")) {
        s_show_png = false;
        s_show_jpg = false;
    }

    ImGui::Separator();
    ImGui::Text("readTerminal / writeTerminal");
    ImGui::TextDisabled("Run the binary from a terminal to use standard input.");
    ImGui::InputText("Line", s_text, sizeof(s_text));
    ImGui::SameLine();
    if (ImGui::Button("Write")) {
        writeTerminal(s_text);
    }

    std::string line;
    while (readTerminal(line)) {
        s_lines.push_back(line);
        if (s_lines.size() > 8) {
            s_lines.erase(s_lines.begin());
        }
    }

    ImGui::BeginChild("terminal-log", ImVec2(0, ImGui::GetFontSize() * 8.0f), true);
    if (s_lines.empty()) {
        ImGui::TextDisabled("no terminal input yet");
    }
    for (const std::string &entry : s_lines) {
        ImGui::TextUnformatted(entry.c_str());
    }
    ImGui::EndChild();

    if (ImGui::Button("Clear")) {
        s_lines.clear();
    }
    ImGui::SameLine();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();

    if (s_show_png) {
        showImage("assets/images/sample.png", 160.0f, 0.0f);
    }
    if (s_show_jpg) {
        showImage("assets/images/sample.jpg", 160.0f, 0.0f);
    }
}
