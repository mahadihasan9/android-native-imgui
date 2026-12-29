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

enum class FileDialogMode {
    Open,
    Save,
    Folder
};

namespace detail {

struct FilePickerState {
    imgui_addons::ImGuiFileBrowser browser;
    bool active = false;
};

}

inline bool pickFile(const char *id, std::string &outPath,
                     const char *extensions = "*.*",
                     FileDialogMode mode = FileDialogMode::Open,
                     const char *button = "Browse...") {
    if (!id || !id[0]) {
        return false;
    }
    static std::map<std::string, std::unique_ptr<detail::FilePickerState>> states;
    std::unique_ptr<detail::FilePickerState> &slot = states[id];
    if (!slot) {
        slot = std::make_unique<detail::FilePickerState>();
    }
    detail::FilePickerState &state = *slot;

    if (ImGui::Button(button ? button : "Browse...")) {
        state.active = true;
        ImGui::OpenPopup(id);
    }
    if (!state.active) {
        return false;
    }

    imgui_addons::ImGuiFileBrowser::DialogMode dialog =
        imgui_addons::ImGuiFileBrowser::DialogMode::OPEN;
    const char *filter = extensions ? extensions : "*.*";
    if (mode == FileDialogMode::Save) {
        dialog = imgui_addons::ImGuiFileBrowser::DialogMode::SAVE;
    } else if (mode == FileDialogMode::Folder) {
        dialog = imgui_addons::ImGuiFileBrowser::DialogMode::SELECT;
        filter = "";
    }

    if (state.browser.showFileDialog(id, dialog, ImVec2(540.0f, 520.0f), filter)) {
        outPath = state.browser.selected_path;
        state.active = false;
        return true;
    }
    if (!ImGui::IsPopupOpen(id)) {
        state.active = false;
    }
    return false;
}

}
