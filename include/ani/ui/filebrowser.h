/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <map>
#include <memory>
#include <string>

#include "imgui.h"
#include "ImGuiFileBrowser.h"

namespace ani::ui {

using ::imgui_addons::ImGuiFileBrowser;

enum class FileDialogMode {
    Open,
    Save,
    Folder
};

namespace detail {

struct FilePickerState {
    ImGuiFileBrowser browser;
    bool active = false;
};

}

inline bool pickFile(const char *button, std::string &outPath,
                     const char *extensions = "*.*",
                     FileDialogMode mode = FileDialogMode::Open,
                     const char *startDir = nullptr) {
    if (!button || !button[0]) {
        return false;
    }
    static std::map<std::string, std::unique_ptr<detail::FilePickerState>> states;
    std::unique_ptr<detail::FilePickerState> &slot = states[button];
    if (!slot) {
        slot = std::make_unique<detail::FilePickerState>();
    }
    detail::FilePickerState &state = *slot;

    if (ImGui::Button(button)) {
        state.active = true;
        if (startDir && startDir[0]) {
            state.browser.setInitialPath(startDir);
        }
        ImGui::OpenPopup(button);
    }
    if (!state.active) {
        return false;
    }

    ImGuiFileBrowser::DialogMode dialog = ImGuiFileBrowser::DialogMode::OPEN;
    const char *filter = extensions ? extensions : "*.*";
    if (mode == FileDialogMode::Save) {
        dialog = ImGuiFileBrowser::DialogMode::SAVE;
    } else if (mode == FileDialogMode::Folder) {
        dialog = ImGuiFileBrowser::DialogMode::SELECT;
        filter = "";
    }

    if (state.browser.showFileDialog(button, dialog, ImVec2(540.0f, 520.0f), filter)) {
        outPath = state.browser.selected_path;
        state.active = false;
        return true;
    }
    if (!ImGui::IsPopupOpen(button)) {
        state.active = false;
    }
    return false;
}

}
