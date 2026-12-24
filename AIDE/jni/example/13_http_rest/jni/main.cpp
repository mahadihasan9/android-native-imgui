/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <string>

#include "ani/http.h"
#include "ani/ui.h"

static char s_url[256] = "https://httpbin.org/anything";
static std::string s_status = "idle";
static std::string s_body;

static void showResponse(const ani::http::Response &response) {
    if (!response.error.empty()) {
        s_status = "error: " + response.error;
        s_body.clear();
        return;
    }
    s_status = "HTTP " + std::to_string(response.status);
    try {
        s_body = response.json().dump(2);
    } catch (...) {
        s_body = response.body;
    }
    if (s_body.size() > 6000) {
        s_body.resize(6000);
        s_body += "\n...";
    }
}

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(30, 110), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(660, 660), ImGuiCond_FirstUseEver);
    ImGui::Begin("HTTP REST");

    ImGui::TextWrapped("HTTP and HTTPS. TLS certificates are verified against the system store.");
    ImGui::InputText("URL", s_url, sizeof(s_url));

    const std::string json = "{\"name\":\"imgui\",\"value\":42}";
    if (ImGui::Button("GET")) {
        showResponse(ani::http::get(s_url));
    }
    ImGui::SameLine();
    if (ImGui::Button("POST")) {
        showResponse(ani::http::post(s_url, json, {{"Content-Type", "application/json"}}));
    }
    ImGui::SameLine();
    if (ImGui::Button("PUT")) {
        showResponse(ani::http::put(s_url, json, {{"Content-Type", "application/json"}}));
    }
    ImGui::SameLine();
    if (ImGui::Button("PATCH")) {
        showResponse(ani::http::patch(s_url, json, {{"Content-Type", "application/json"}}));
    }
    ImGui::SameLine();
    if (ImGui::Button("DELETE")) {
        showResponse(ani::http::del(s_url));
    }

    ImGui::Separator();
    ImGui::Text("%s", s_status.c_str());
    ImGui::BeginChild("response", ImVec2(0, 0), ImGuiChildFlags_Borders);
    ImGui::TextUnformatted(s_body.c_str());
    ImGui::EndChild();

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
