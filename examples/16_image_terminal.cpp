/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>
#include <string>

#include "ani/ani.h"

static bool s_show_png = true;
static bool s_show_jpg = true;
static bool s_announced = false;
static char s_send[128] = "hello from the terminal";
static std::string s_last_line;
static int s_line_count = 0;

void ui_main() {
    if (!s_announced) {
        s_announced = true;
        writeTerminal("example_16: terminal ready. Type a line and press Enter.");
        LOGI("terminal bridge started from ui_main()");
    }

    std::string line;
    while (readTerminal(line)) {
        s_last_line = line;
        ++s_line_count;
        writeTerminal("echo: " + line);
    }

    ImGui::SetNextWindowPos(ImVec2(40, 110), ImGuiCond_FirstUseEver);
    ImGui::Begin("Image + terminal");

    ImGui::Text("PNG and JPG are embedded at build time.");
    ImGui::TextDisabled("showImage() never opens the file at runtime.");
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
    ImGui::Text("Terminal bridge (stdin and stdout)");
    ImGui::TextDisabled("Run ./example_16_image_terminal from a Linux, Termux or MT terminal.");
    ImGui::TextDisabled("Lines typed there are echoed back to that terminal.");
    ImGui::InputText("Send", s_send, sizeof(s_send));
    ImGui::SameLine();
    if (ImGui::Button("Write")) {
        writeTerminal(s_send);
    }

    ImGui::Separator();
    ImGui::Text("readTerminal() lines: %d", s_line_count);
    ImGui::TextWrapped("Last line: %s", s_last_line.empty() ? "(none yet)" : s_last_line.c_str());
    if (ImGui::Button("Clear")) {
        s_last_line.clear();
        s_line_count = 0;
    }

    ImGui::Separator();
    ImGui::Text("Colored terminal logs");
    if (ImGui::Button("LOGI")) {
        LOGI("info message at frame %d", ImGui::GetFrameCount());
    }
    ImGui::SameLine();
    if (ImGui::Button("LOGW")) {
        LOGW("warning message at frame %d", ImGui::GetFrameCount());
    }
    ImGui::SameLine();
    if (ImGui::Button("LOGE")) {
        LOGE("error message at frame %d", ImGui::GetFrameCount());
    }
    ImGui::SameLine();
    if (ImGui::Button("LOGD")) {
        LOGD("debug message at frame %d", ImGui::GetFrameCount());
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();

    if (s_show_png) {
        showImage("sample.png", 160.0f, 0.0f);
    }
    if (s_show_jpg) {
        showImage("sample.jpg", 160.0f, 0.0f);
    }
}
