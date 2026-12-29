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
#include "ani/ui/wheel.h"
#include "ani/config.h"
#include "examplelibs/examplelibs.h"

static bool s_touch_through = false;
static bool s_block_ss = false;
static bool s_debug = false;
static char s_password[64] = "";
static char s_name[96] = "player";
static float s_speed = 1.0f;
static int s_level = 4;
static bool s_enabled = true;

void ui_main() {
    ImGuiIO &io = ImGui::GetIO();
    ImVec2 center(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    ImGui::SetNextWindowPos(center, ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 22.0f, 0.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin("android-native-imgui")) {
        ImGui::End();
        return;
    }

    ImGui::Text("Built-in helpers");

    if (ani::ui::toggle("Touch through", &s_touch_through)) {
        setTouchThrough(s_touch_through);
        notify(s_touch_through ? "Touches pass through the menu"
                               : "Menu touches are captured",
               NotifyType::Success);
    }

    if (ani::ui::toggle("Block screenshot", &s_block_ss)) {
        blockSS(s_block_ss);
        notify(s_block_ss ? "Screenshot blocking on" : "Screenshot blocking off", NotifyType::Success);
    }

    if (ani::ui::toggle("Terminal log", &s_debug)) {
        debug(s_debug);
    }

    ImGui::Separator();
    ImGui::Text("Widgets");

    ImGui::InputText("Name", s_name, sizeof(s_name));
    ImGui::SliderFloat("Speed", &s_speed, 0.0f, 10.0f, "%.2f");
    ani::ui::toggle("Enabled", &s_enabled);

    ImGui::Separator();
    ImGui::Text("Wheels");

    if (ImGui::BeginTable("wheels", 2, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableSetupColumn("speed", ImGuiTableColumnFlags_WidthStretch, 1.6f);
        ImGui::TableSetupColumn("level", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        wheelFloat("Speed", &s_speed, 0.0f, 10.0f);
        ImGui::TableSetColumnIndex(1);
        wheelIntVertical("Level", &s_level, 1, 10);
        ImGui::EndTable();
    }

    if (ImGui::Button("Info toast")) {
        notify("This is an info toast", NotifyType::Info);
    }
    ImGui::SameLine();
    if (ImGui::Button("Warning toast")) {
        notify("This is a warning toast", NotifyType::Warning);
    }
    ImGui::SameLine();
    if (ImGui::Button("Error toast")) {
        notify("This is an error toast", NotifyType::Error);
    }

    ImGui::Separator();
    ImGui::Text("Config");

    ImGui::InputText("Config password", s_password, sizeof(s_password));
    const char *config_password = s_password[0] ? s_password : nullptr;

    if (ImGui::Button("Save config")) {
        nlohmann::json data;
        data["name"] = s_name;
        data["speed"] = s_speed;
        data["level"] = s_level;
        data["enabled"] = s_enabled;
        data["touch_through"] = s_touch_through;
        saveConfig(data, configPath(), config_password);
        notify("Config saved", NotifyType::Success);
    }
    ImGui::SameLine();
    if (ImGui::Button("Load config")) {
        nlohmann::json data = loadConfig(config_password, configPath());
        if (data.is_object() && !data.empty()) {
            s_name[0] = '\0';
            std::string name = data.value("name", std::string("player"));
            std::snprintf(s_name, sizeof(s_name), "%s", name.c_str());
            s_speed = data.value("speed", 1.0f);
            s_level = data.value("level", 4);
            s_enabled = data.value("enabled", true);
            s_touch_through = data.value("touch_through", false);
            setTouchThrough(s_touch_through);
            notify("Config loaded", NotifyType::Success);
        } else {
            notify("No config found", NotifyType::Warning);
        }
    }

    ImGui::TextDisabled("%s", configPath().c_str());

    ImGui::Separator();
    ImGui::Text("Example Libs: examplelibs::sum(12, 30) = %d", examplelibs::sum(12, 30));

    ImGui::Separator();
    ImGui::Text("Memory");

    if (ImGui::Button("Test patchWithAsm (no-op)")) {
        notify("patchWithAsm is available", NotifyType::Info);
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
