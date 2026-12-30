/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <string>

#include "ani/terminal.h"
#include "ani/ui.h"

static bool s_authenticated = false;
static bool s_prompt_shown = false;
static std::string s_last_result;

void ui_main() {
    if (!s_prompt_shown) {
        s_prompt_shown = true;
        ani::writeTerminal("Enter your password:");
    }

    std::string password;
    while (!s_authenticated && ani::readTerminal(password)) {
        if (password == "admin") {
            s_authenticated = true;
            s_last_result = "Congratulations! Authentication successful.";
            ani::writeTerminal("Congratulations!");
        } else {
            s_last_result = "Wrong password. Try again.";
            ani::writeTerminal("Wrong password. Try again.");
            ani::writeTerminal("Enter your password:");
        }
    }

    if (!s_authenticated) {
        return;
    }

    ImGui::SetNextWindowPos(ImVec2(80.0f, 160.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560.0f, 280.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Terminal password example");

    ImGui::TextWrapped("%s", s_last_result.c_str());
    ImGui::Separator();
    ImGui::TextWrapped("This window opens after the terminal receives the password 'admin'.");
    ImGui::TextWrapped("readTerminal() receives complete stdin lines.");
    ImGui::TextWrapped("writeTerminal() prints text back to the terminal.");

    if (ImGui::Button("Send status to terminal")) {
        ani::writeTerminal(s_last_result);
    }

    ImGui::SameLine();
    if (ImGui::Button("Reset")) {
        s_authenticated = false;
        s_prompt_shown = false;
        s_last_result.clear();
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
