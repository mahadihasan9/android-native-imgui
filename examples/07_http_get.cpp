/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>

#include "ani/http.h"
#include "ani/ui.h"
#include "ani/ui/notify.h"
#include "ani/ui/spinner.h"

static char s_url[256] = "http://example.com/";
static std::string s_status = "idle";
static char s_body[8192] = "";
static ani::async::Task<ani::http::Response> s_task;
static bool s_json_response = false;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(90, 130), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(820, 700), ImGuiCond_FirstUseEver);
    ImGui::Begin("HTTP (plain)");

    ImGui::InputText("URL", s_url, sizeof(s_url));
    if (ImGui::Button("GET")) {
        s_json_response = false;
        s_task = ani::http::getAsync(s_url);
        s_status = "loading...";
    }
    ImGui::SameLine();
    if (ImGui::Button("GET JSON")) {
        s_json_response = true;
        s_task = ani::http::getAsync(s_url);
        s_status = "loading...";
    }
    if (s_task.pending()) {
        ani::ui::loading("http_loading", true, "Fetching in background...");
    } else if (s_task.valid()) {
        ani::http::Response response;
        bool ok = s_task.take(response);
        s_status = ok && response.error.empty()
                       ? "status " + std::to_string(response.status)
                       : (response.error.empty() ? s_task.failed() ? "failed" : "cancelled"
                                                 : response.error);
        if (ok) {
            if (s_json_response) {
                nlohmann::json data = response.json();
                std::snprintf(s_body, sizeof(s_body), "%s", data.dump(2).c_str());
            } else {
                std::snprintf(s_body, sizeof(s_body), "%s", response.body.c_str());
            }
        }
        ani::notify(s_status.c_str(), ok && response.ok() ? NotifyType::Success : NotifyType::Error);
        s_task.reset();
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
