/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>

#include "ani/http.h"
#include "ani/ui.h"
#include "ani/ui/notify.h"

static char s_url[256] = "http://example.com/";
static std::string s_status = "idle";
static char s_body[8192] = "";

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(90, 130), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(820, 700), ImGuiCond_FirstUseEver);
    ImGui::Begin("HTTP (plain)");

    ImGui::InputText("URL", s_url, sizeof(s_url));
    if (ImGui::Button("GET")) {
        ani::http::Response response = ani::http::get(s_url);
        s_status = response.error.empty()
                       ? "status " + std::to_string(response.status)
                       : response.error;
        std::snprintf(s_body, sizeof(s_body), "%s", response.body.c_str());
        notify(s_status.c_str(), response.ok() ? NotifyType::Success : NotifyType::Error);
    }
    ImGui::SameLine();
    if (ImGui::Button("GET JSON")) {
        ani::http::Response response = ani::http::get(s_url);
        nlohmann::json data = response.json();
        s_status = "json " + std::to_string(response.status);
        std::snprintf(s_body, sizeof(s_body), "%s", data.dump(2).c_str());
    }

    ImGui::Text("Result: %s", s_status.c_str());
    ImGui::InputTextMultiline("##body", s_body, sizeof(s_body), ImVec2(-1, -1),
                              ImGuiInputTextFlags_ReadOnly);

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
