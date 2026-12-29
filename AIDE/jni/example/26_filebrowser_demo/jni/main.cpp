/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>

#include "ani/ui.h"
#include "ani/ui/filebrowser.h"

static imgui_addons::ImGuiFileBrowser s_browser;
static int s_mode = 0;
static bool s_open_on_start = true;
static char s_result[512] = "No selection yet.";
static std::string s_quick_path;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(100, 140), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(520, 340), ImGuiCond_FirstUseEver);
    ImGui::Begin("File browser");

    ImGui::Text("Quick pick with the one-call helper:");
    if (ani::ui::pickFile("Quick pick file", s_quick_path, ".txt,.log,*.*")) {
        std::snprintf(s_result, sizeof(s_result), "%s", s_quick_path.c_str());
    }
    ImGui::TextWrapped("Quick path: %s", s_quick_path.empty() ? "(none)" : s_quick_path.c_str());

    ImGui::Separator();
    ImGui::Text("Advanced ImGuiFileBrowser API:");
    ImGui::Text("Choose a dialog mode, then tap Browse.");
    ImGui::Separator();

    ImGui::RadioButton("Open", &s_mode, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Save", &s_mode, 1);
    ImGui::SameLine();
    ImGui::RadioButton("Folder", &s_mode, 2);

    if (ImGui::Button("Browse...") || s_open_on_start) {
        s_open_on_start = false;
        ImGui::OpenPopup("Browse...");
    }

    imgui_addons::ImGuiFileBrowser::DialogMode mode =
        imgui_addons::ImGuiFileBrowser::DialogMode::OPEN;
    const char *valid_types = "*.*";
    if (s_mode == 1) {
        mode = imgui_addons::ImGuiFileBrowser::DialogMode::SAVE;
        valid_types = ".txt,.log,*.*";
    } else if (s_mode == 2) {
        mode = imgui_addons::ImGuiFileBrowser::DialogMode::SELECT;
        valid_types = "";
    }

    if (s_browser.showFileDialog("Browse...", mode, ImVec2(520.0f, 520.0f), valid_types)) {
        std::snprintf(s_result, sizeof(s_result), "%s\n%s",
                      s_browser.selected_fn.c_str(),
                      s_browser.selected_path.c_str());
    }

    ImGui::Separator();
    ImGui::TextWrapped("%s", s_result);

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
