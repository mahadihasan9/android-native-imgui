/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <string>

#include "ani/ui.h"
#include "ani/ui/filebrowser.h"
#include "ani/video.h"

void ui_main() {
    static std::string file_path;

    ImGui::SetNextWindowSize(ImVec2(500, 500), ImGuiCond_FirstUseEver);
    ImGui::Begin("Hello");
    ImGui::Text("android-native-imgui is running. fps: %d", ani::FPS());

    ani::ui::pickFile("Pick a file", file_path, ".mp4");

    ImGui::Text("Selected file: %s", file_path.c_str());

    if (!file_path.empty()) {
        ani::showVideo(file_path.c_str(), true);
    }

    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();
}
