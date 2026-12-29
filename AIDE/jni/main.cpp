/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>
#include <string>

#include "ani/ui.h"
#include "ani/ui/notify.h"
#include "ani/ui/toggle.h"
#include "ani/ui/spinner.h"
#include "ani/ui/datetime.h"
#include "ani/config.h"
#include "examplelibs/examplelibs.h"

static bool s_touch_through = false;
static bool s_block_ss = false;
static bool s_debug = false;
static char s_password[64] = "";
static char s_name[96] = "player";
static float s_speed = 1.0f;
static bool s_enabled = true;
static int s_target_fps = 60;
static int s_idle_fps = 30;
static char s_status[192] = "Ready";

static void sectionHeader(const char *title) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.42f, 0.78f, 1.00f, 1.0f));
    ImGui::TextUnformatted(title);
    ImGui::PopStyleColor();
    ImGui::Separator();
}

void ui_main() {
    ImGuiIO &io = ImGui::GetIO();
    ImVec2 center(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    ImGui::SetNextWindowPos(center, ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(
        ImVec2(ImGui::GetFontSize() * 24.0f,
               ImGui::GetFontSize() * 25.0f),
        ImGuiCond_FirstUseEver);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 7.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.055f, 0.075f, 0.115f, 0.985f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.075f, 0.125f, 0.180f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.075f, 0.125f, 0.180f, 1.0f));
    if (!ImGui::Begin("android-native-imgui  |  Main")) {
        ImGui::End();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(3);
        return;
    }

    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.095f, 0.145f, 0.205f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.20f, 0.36f, 0.52f, 0.70f));
    if (ImGui::BeginChild("hero", ImVec2(0.0f, ImGui::GetFontSize() * 3.2f),
                          ImGuiChildFlags_Borders)) {
        ani::ui::spinner("live", ani::ui::SpinnerType::Pulsar,
                         ImColor(0.35f, 0.78f, 1.00f, 1.0f),
                         nullptr, 12.0f, 3.0f, 2.6f);
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.78f, 0.91f, 1.00f, 1.0f));
        ImGui::TextUnformatted("NATIVE OVERLAY");
        ImGui::PopStyleColor();
        ImGui::TextDisabled("%dx%d  |  %d FPS  |  %d idle",
                            ani::screenWidth(), ani::screenHeight(),
                            ani::targetFPS(), ani::idleFPS());
        ImGui::EndGroup();
    }
    ImGui::EndChild();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();

    if (ImGui::BeginTabBar("main_tabs", ImGuiTabBarFlags_FittingPolicyScroll)) {
        if (ImGui::BeginTabItem("Controls")) {
            sectionHeader("DISPLAY");
            if (ImGui::BeginTable("display_clock", 2, ImGuiTableFlags_SizingStretchSame)) {
                ImGui::TableSetupColumn("clock", ImGuiTableColumnFlags_WidthStretch, 1.05f);
                ImGui::TableSetupColumn("toggles", ImGuiTableColumnFlags_WidthStretch, 1.35f);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                std::tm now = ani::ui::localNow();
                ani::ui::analogClock("display_clock", now, 172.0f);
                ImGui::TableSetColumnIndex(1);
                if (ani::ui::toggle("Touch through", &s_touch_through)) {
                    setTouchThrough(s_touch_through);
                    std::snprintf(s_status, sizeof(s_status), "%s",
                                  s_touch_through ? "Touch-through enabled"
                                                  : "Touch-through disabled");
                    notify(s_status, NotifyType::Success);
                }
                if (ani::ui::toggle("Block screenshot", &s_block_ss)) {
                    blockSS(s_block_ss);
                    std::snprintf(s_status, sizeof(s_status), "%s",
                                  s_block_ss ? "Screenshot blocking enabled"
                                             : "Screenshot blocking disabled");
                    notify(s_status, NotifyType::Success);
                }
                if (ani::ui::toggle("Terminal log", &s_debug)) {
                    debug(s_debug);
                    std::snprintf(s_status, sizeof(s_status), "%s",
                                  s_debug ? "Terminal logging enabled"
                                          : "Terminal logging disabled");
                }
                ImGui::EndTable();
            }

            sectionHeader("PERFORMANCE");
            if (ImGui::SliderInt("Active FPS", &s_target_fps, 15, 120)) {
                ani::setTargetFPS(s_target_fps);
            }
            if (ImGui::SliderInt("Idle FPS", &s_idle_fps, 5, 60)) {
                ani::setIdleFPS(s_idle_fps);
            }

            sectionHeader("WIDGETS");
            ImGui::InputText("Name", s_name, sizeof(s_name));
            ImGui::SliderFloat("Speed", &s_speed, 0.0f, 10.0f, "%.2f");
            ani::ui::toggle("Enabled", &s_enabled);
            if (ImGui::BeginTable("animations", 1, ImGuiTableFlags_SizingStretchSame)) {
                ImGui::TableSetupColumn("animations", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextDisabled("ANIMATIONS");
                ani::ui::spinner("orbit", ani::ui::SpinnerType::Rainbow,
                                 ImColor(0.35f, 0.78f, 1.00f, 1.0f),
                                 nullptr, 14.0f, 3.0f, 2.4f);
                ImGui::SameLine();
                ani::ui::spinner("dots", ani::ui::SpinnerType::BounceDots,
                                 ImColor(0.58f, 0.88f, 0.68f, 1.0f),
                                 nullptr, 12.0f, 3.0f, 2.8f);
                ani::ui::spinner("pulse", ani::ui::SpinnerType::Pulsar,
                                 ImColor(0.86f, 0.68f, 0.35f, 1.0f),
                                 nullptr, 14.0f, 3.0f, 2.2f);
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Config")) {
            sectionHeader("CONFIGURATION");
            ImGui::InputText("Config password", s_password, sizeof(s_password),
                             ImGuiInputTextFlags_Password);
            const char *config_password = s_password[0] ? s_password : nullptr;
            if (ImGui::Button("Save", ImVec2(-1, 0))) {
                nlohmann::json data;
                data["name"] = s_name;
                data["speed"] = s_speed;
                data["enabled"] = s_enabled;
                data["touch_through"] = s_touch_through;
                saveConfig(data, configPath(), config_password);
                std::snprintf(s_status, sizeof(s_status), "Configuration saved");
                notify(s_status, NotifyType::Success);
            }
            if (ImGui::Button("Load", ImVec2(-1, 0))) {
                nlohmann::json data = loadConfig(config_password, configPath());
                if (data.is_object() && !data.empty()) {
                    s_name[0] = '\0';
                    std::string name = data.value("name", std::string("player"));
                    std::snprintf(s_name, sizeof(s_name), "%s", name.c_str());
                    s_speed = data.value("speed", 1.0f);
                    s_enabled = data.value("enabled", true);
                    s_touch_through = data.value("touch_through", false);
                    setTouchThrough(s_touch_through);
                    std::snprintf(s_status, sizeof(s_status), "Configuration loaded");
                    notify(s_status, NotifyType::Success);
                } else {
                    std::snprintf(s_status, sizeof(s_status), "No configuration found");
                    notify(s_status, NotifyType::Warning);
                }
            }
            ImGui::Spacing();
            ImGui::TextDisabled("%s", configPath().c_str());
            ImGui::TextDisabled("Example Libs: sum(12, 30) = %d",
                                examplelibs::sum(12, 30));
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("About")) {
            sectionHeader("SYSTEM");
            ImGui::TextWrapped("Standalone native ImGui overlay");
            ImGui::Text("Target FPS: %d", ani::targetFPS());
            ImGui::Text("Idle FPS: %d", ani::idleFPS());
            ImGui::Text("Touch through: %s", s_touch_through ? "ON" : "OFF");
            ImGui::Text("Screenshot blocking: %s", s_block_ss ? "ON" : "OFF");
            sectionHeader("NOTIFICATIONS");
            if (ImGui::Button("Info")) notify("Information toast", NotifyType::Info);
            ImGui::SameLine();
            if (ImGui::Button("Warning")) notify("Warning toast", NotifyType::Warning);
            ImGui::SameLine();
            if (ImGui::Button("Error")) notify("Error toast", NotifyType::Error);
            ImGui::SameLine();
            if (ImGui::Button("Success")) notify("Success toast", NotifyType::Success);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::Separator();
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.68f, 0.82f, 0.68f, 1.0f));
    ImGui::TextWrapped("Status: %s", s_status);
    ImGui::PopStyleColor();
    if (ImGui::Button("Exit", ImVec2(-1, ImGui::GetFontSize() * 1.8f))) {
        ani::requestExit();
    }

    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(3);
}
