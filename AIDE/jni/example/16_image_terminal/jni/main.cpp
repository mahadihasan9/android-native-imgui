/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>
#include <memory>
#include <string>

#include "ani/images.h"
#include "ani/log.h"
#include "ani/terminal.h"
#include "ani/ui.h"
#include "ani/ui/filebrowser.h"

static bool s_inline_png = true;
static bool s_show_picked = true;
static bool s_announced = false;
static char s_send[128] = "hello from the terminal";
static std::string s_last_line;
static std::string s_picked_image;
static int s_line_count = 0;
static std::unique_ptr<ani::image::Viewer> s_viewer;

void ui_main() {
    if (!s_announced) {
        s_announced = true;
        ani::writeTerminal("example_16: terminal ready. Type a line and press Enter.");
        ani::LOGI("terminal bridge started from ui_main()");
    }

    std::string line;
    while (ani::readTerminal(line)) {
        s_last_line = line;
        ++s_line_count;
        ani::writeTerminal("echo: " + line);
    }

    ImGui::SetNextWindowPos(ImVec2(40, 110), ImGuiCond_FirstUseEver);
    ImGui::Begin("Image + terminal");

    ImGui::Text("PNG and JPG are embedded at build time (runtime files in AIDE).");
    ImGui::TextDisabled("Inline images draw inside this window; separate windows stay open.");
    ImGui::Checkbox("Inline PNG", &s_inline_png);
    ImGui::SameLine();
    if (ImGui::Button("Open separate JPG")) {
        ani::showImage("sample.jpg", 160.0f, 0.0f, true);
    }
    ImGui::SameLine();
    if (ImGui::Button("Close separate JPG")) {
        ani::closeImage("sample.jpg");
    }
    if (s_inline_png) {
        ani::showImage("sample.png", 160.0f, 0.0f, false);
    }

    ImGui::Separator();
    ImGui::Text("Pick a runtime image");
    ImGui::TextDisabled("Browse device storage for a PNG or JPG file.");
    std::string picked;
    if (ani::ui::pickFile("Pick runtime image", picked, ".png,.jpg,.jpeg")) {
        if (!s_picked_image.empty()) {
            ani::closeImage(s_picked_image.c_str());
        }
        s_picked_image = picked;
        s_show_picked = true;
    }
    if (!s_picked_image.empty()) {
        ImGui::TextWrapped("Picked: %s", s_picked_image.c_str());
        ImGui::Checkbox("Show picked image", &s_show_picked);
        ImGui::SameLine();
        if (ImGui::Button("Close picked image")) {
            ani::closeImage(s_picked_image.c_str());
            s_picked_image.clear();
            s_show_picked = true;
        }
        if (s_show_picked) {
            ani::showImage(s_picked_image.c_str(), 160.0f, 0.0f, false);
        }
    } else {
        ImGui::TextDisabled("No runtime image picked yet.");
    }

    ImGui::Separator();
    ImGui::Text("Class-based image::Viewer");
    if (ImGui::Button("Open viewer")) {
        if (!s_viewer) {
            s_viewer = std::make_unique<ani::image::Viewer>("sample.png", 120.0f, 0.0f,
                                                            true);
        }
        s_viewer->show();
    }
    ImGui::SameLine();
    if (ImGui::Button("Show(false)")) {
        if (s_viewer) {
            s_viewer->show(false);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Close viewer")) {
        if (s_viewer) {
            s_viewer->close();
            s_viewer.reset();
        }
    }

    ImGui::Separator();
    ImGui::Text("Terminal bridge (stdin and stdout)");
    ImGui::TextDisabled("Run ./example_16_image_terminal from a Linux, Termux or MT terminal.");
    ImGui::TextDisabled("Lines typed there are echoed back to that terminal.");
    ImGui::InputText("Send", s_send, sizeof(s_send));
    ImGui::SameLine();
    if (ImGui::Button("Write")) {
        ani::writeTerminal(s_send);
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
        ani::LOGI("info message at frame %d", ImGui::GetFrameCount());
    }
    ImGui::SameLine();
    if (ImGui::Button("LOGW")) {
        ani::LOGW("warning message at frame %d", ImGui::GetFrameCount());
    }
    ImGui::SameLine();
    if (ImGui::Button("LOGE")) {
        ani::LOGE("error message at frame %d", ImGui::GetFrameCount());
    }
    ImGui::SameLine();
    if (ImGui::Button("LOGD")) {
        ani::LOGD("debug message at frame %d", ImGui::GetFrameCount());
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();
}
