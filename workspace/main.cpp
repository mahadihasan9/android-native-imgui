/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <algorithm>
#include <cstdio>
#include <string>

#include "ani/config.h"
#include "ani/ui.h"
#include "ani/ui/datetime.h"
#include "ani/ui/notify.h"
#include "ani/ui/spinner.h"
#include "ani/ui/toggle.h"

static bool s_touch_through = false;
static bool s_block_ss = false;
static bool s_debug = false;
static char s_password[64] = "";
static char s_name[96] = "player";
static float s_speed = 1.0f;
static bool s_enabled = true;
static int s_target_fps = 60;
static char s_status[192] = "Ready";

static const ImVec4 kAccent(0.36f, 0.72f, 1.00f, 1.00f);
static const ImVec4 kMuted(0.56f, 0.65f, 0.78f, 1.00f);

static void sectionHeader(const char *title, const char *hint = nullptr) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, kAccent);
    ImGui::TextUnformatted(title);
    ImGui::PopStyleColor();
    if (hint && *hint) {
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
        ImGui::TextUnformatted(hint);
        ImGui::PopStyleColor();
    }
    ImGui::Separator();
    ImGui::Spacing();
}

static bool optionToggle(const char *label, const char *description, bool *value) {
    bool changed = ani::ui::toggle(label, value);
    ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
    ImGui::TextWrapped("%s", description);
    ImGui::PopStyleColor();
    ImGui::Spacing();
    return changed;
}

void ui_main() {
    ImGuiIO &io = ImGui::GetIO();
    const float windowWidth =
        std::min(io.DisplaySize.x - 28.0f, std::max(420.0f, ImGui::GetFontSize() * 24.0f));

    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(windowWidth, 0.0f), ImGuiCond_Always);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 16.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 16.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f, 9.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.035f, 0.055f, 0.090f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.22f, 0.42f, 0.62f, 0.55f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.055f, 0.090f, 0.145f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.065f, 0.110f, 0.175f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.095f, 0.135f, 0.195f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.125f, 0.180f, 0.255f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.150f, 0.215f, 0.300f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0.30f, 0.66f, 0.98f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(0.44f, 0.78f, 1.00f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.24f, 0.38f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.16f, 0.32f, 0.50f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.20f, 0.40f, 0.62f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(0.22f, 0.36f, 0.52f, 0.45f));

    if (!ImGui::Begin("android-native-imgui", nullptr,
                      ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                          ImGuiWindowFlags_NoScrollbar)) {
        ImGui::End();
        ImGui::PopStyleColor(13);
        ImGui::PopStyleVar(5);
        return;
    }

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.070f, 0.110f, 0.165f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.22f, 0.45f, 0.68f, 0.50f));
    if (ImGui::BeginChild("hero", ImVec2(0.0f, ImGui::GetFontSize() * 4.4f),
                          ImGuiChildFlags_Borders,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ani::ui::spinner("live", ani::ui::SpinnerType::Pulsar,
                         ImColor(0.36f, 0.74f, 1.00f, 1.00f), nullptr, 15.0f, 4.0f, 2.4f);
        ImGui::SameLine(0.0f, 12.0f);
        ImGui::BeginGroup();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.90f, 0.96f, 1.00f, 1.00f));
        ImGui::TextUnformatted("NATIVE OVERLAY");
        ImGui::PopStyleColor();
        char metrics[96];
        std::snprintf(metrics, sizeof(metrics), "%dx%d  |  %d FPS  |  OpenGL ES 3",
                      ani::screenWidth(), ani::screenHeight(), ani::FPS());
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.64f, 0.82f, 0.95f, 1.00f));
        ImGui::TextUnformatted(metrics);
        ImGui::PopStyleColor();
        ImGui::EndGroup();
    }
    ImGui::EndChild();
    ImGui::PopStyleColor(2);

    ImGui::Spacing();
    if (ImGui::BeginTabBar("main_tabs", ImGuiTabBarFlags_FittingPolicyScroll)) {
        if (ImGui::BeginTabItem("Controls")) {
            sectionHeader("DISPLAY", "touch, capture and logs");
            if (ImGui::BeginTable("display_clock", 2, ImGuiTableFlags_SizingStretchSame)) {
                ImGui::TableSetupColumn("clock", ImGuiTableColumnFlags_WidthStretch, 1.15f);
                ImGui::TableSetupColumn("toggles", ImGuiTableColumnFlags_WidthStretch, 1.20f);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                const float clockDiameter = 230.0f;
                const float clockAvail = ImGui::GetContentRegionAvail().x;
                if (clockAvail > clockDiameter) {
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (clockAvail - clockDiameter) * 0.5f);
                }
                std::tm now = ani::ui::localNow();
                ani::ui::analogClock("display_clock", now, clockDiameter);
                ImGui::TableSetColumnIndex(1);
                if (optionToggle("Touch through", "Pass touches to the app below.", &s_touch_through)) {
                    ani::setTouchThrough(s_touch_through);
                    std::snprintf(s_status, sizeof(s_status), "%s",
                                  s_touch_through ? "Touch-through enabled"
                                                  : "Touch-through disabled");
                    ani::notify(s_status, NotifyType::Success);
                }
                if (optionToggle("Block screenshots", "Apply FLAG_SECURE to the surface.", &s_block_ss)) {
                    ani::blockSS(s_block_ss);
                    std::snprintf(s_status, sizeof(s_status), "%s",
                                  s_block_ss ? "Screenshot blocking enabled"
                                             : "Screenshot blocking disabled");
                    ani::notify(s_status, NotifyType::Success);
                }
                if (optionToggle("Terminal log", "Mirror engine logs to stderr.", &s_debug)) {
                    ani::debug(s_debug);
                    std::snprintf(s_status, sizeof(s_status), "%s",
                                  s_debug ? "Terminal logging enabled"
                                          : "Terminal logging disabled");
                    ani::notify(s_status, NotifyType::Success);
                }
                ImGui::EndTable();
            }

            sectionHeader("PERFORMANCE", "frame limiter");
            if (ImGui::SliderInt("FPS", &s_target_fps, 0, 120)) {
                ani::setFPS(s_target_fps);
            }
            ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
            ImGui::TextDisabled("0 removes the frame limit.");
            ImGui::PopStyleColor();

            sectionHeader("WIDGETS", "live controls");
            if (ImGui::BeginTable("widgets", 2, ImGuiTableFlags_SizingStretchSame)) {
                ImGui::TableSetupColumn("left", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                ImGui::TableSetupColumn("right", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::InputText("Name", s_name, sizeof(s_name));
                ImGui::TableSetColumnIndex(1);
                ImGui::SliderFloat("Speed", &s_speed, 0.0f, 10.0f, "%.2f");
                ImGui::EndTable();
            }
            ani::ui::toggle("Enabled", &s_enabled);
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
            ImGui::TextDisabled("  animations");
            ImGui::PopStyleColor();

            if (ImGui::BeginTable("animations", 3, ImGuiTableFlags_SizingStretchSame)) {
                ImGui::TableSetupColumn("rainbow", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                ImGui::TableSetupColumn("dots", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                ImGui::TableSetupColumn("pulse", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ani::ui::spinner("orbit", ani::ui::SpinnerType::Rainbow,
                                 ImColor(0.36f, 0.74f, 1.00f, 1.00f), nullptr, 12.0f, 3.0f, 2.4f);
                ImGui::SameLine();
                ImGui::AlignTextToFramePadding();
                ImGui::TextDisabled("Rainbow");
                ImGui::TableSetColumnIndex(1);
                ani::ui::spinner("dots", ani::ui::SpinnerType::BounceDots,
                                 ImColor(0.58f, 0.88f, 0.68f, 1.00f), nullptr, 10.0f, 3.0f, 2.8f);
                ImGui::SameLine();
                ImGui::AlignTextToFramePadding();
                ImGui::TextDisabled("Dots");
                ImGui::TableSetColumnIndex(2);
                ani::ui::spinner("pulse", ani::ui::SpinnerType::Pulsar,
                                 ImColor(0.92f, 0.72f, 0.40f, 1.00f), nullptr, 12.0f, 3.0f, 2.2f);
                ImGui::SameLine();
                ImGui::AlignTextToFramePadding();
                ImGui::TextDisabled("Pulsar");
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Config")) {
            sectionHeader("CONFIGURATION", "encrypted JSON");
            ImGui::InputText("Config password", s_password, sizeof(s_password),
                             ImGuiInputTextFlags_Password);
            const char *config_password = s_password[0] ? s_password : nullptr;

            if (ImGui::Button("Save", ImVec2(-1.0f, 0.0f))) {
                nlohmann::json data;
                data["name"] = s_name;
                data["speed"] = s_speed;
                data["enabled"] = s_enabled;
                data["touch_through"] = s_touch_through;
                ani::saveConfig(data, ani::configPath(), config_password);
                std::snprintf(s_status, sizeof(s_status), "Configuration saved");
                ani::notify(s_status, NotifyType::Success);
            }

            if (ImGui::Button("Load", ImVec2(-1.0f, 0.0f))) {
                nlohmann::json data = ani::loadConfig(config_password, ani::configPath());
                if (data.is_object() && !data.empty()) {
                    s_name[0] = '\0';
                    std::string name = data.value("name", std::string("player"));
                    std::snprintf(s_name, sizeof(s_name), "%s", name.c_str());
                    s_speed = data.value("speed", 1.0f);
                    s_enabled = data.value("enabled", true);
                    s_touch_through = data.value("touch_through", false);
                    ani::setTouchThrough(s_touch_through);
                    std::snprintf(s_status, sizeof(s_status), "Configuration loaded");
                    ani::notify(s_status, NotifyType::Success);
                } else {
                    std::snprintf(s_status, sizeof(s_status), "No configuration found");
                    ani::notify(s_status, NotifyType::Warning);
                }
            }

            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, kMuted);
            ImGui::TextWrapped("%s", ani::configPath().c_str());
            ImGui::PopStyleColor();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("About")) {
            sectionHeader("SYSTEM");
            ImGui::TextWrapped("Standalone native ImGui overlay");
            ImGui::Text("FPS: %d", ani::FPS());
            ImGui::Text("Touch through: %s", s_touch_through ? "ON" : "OFF");
            ImGui::Text("Screenshot blocking: %s", s_block_ss ? "ON" : "OFF");

            sectionHeader("NOTIFICATIONS");
            if (ImGui::Button("Info")) ani::notify("Information toast", NotifyType::Info);
            ImGui::SameLine();
            if (ImGui::Button("Warning")) ani::notify("Warning toast", NotifyType::Warning);
            ImGui::SameLine();
            if (ImGui::Button("Error")) ani::notify("Error toast", NotifyType::Error);
            ImGui::SameLine();
            if (ImGui::Button("Success")) ani::notify("Success toast", NotifyType::Success);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.065f, 0.105f, 0.155f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.22f, 0.42f, 0.62f, 0.35f));
    if (ImGui::BeginChild("footer_status", ImVec2(0.0f, 0.0f),
                          ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY,
                          ImGuiWindowFlags_NoScrollbar)) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.68f, 0.86f, 0.72f, 1.00f));
        ImGui::TextWrapped("Status: %s", s_status);
        ImGui::PopStyleColor();
    }
    ImGui::EndChild();
    ImGui::PopStyleColor(2);

    if (ImGui::Button("Exit", ImVec2(-1.0f, ImGui::GetFontSize() * 1.6f))) {
        ani::requestExit();
    }

    ImGui::End();
    ImGui::PopStyleColor(13);
    ImGui::PopStyleVar(5);
}
