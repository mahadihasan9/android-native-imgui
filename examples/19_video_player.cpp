/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>
#include <memory>
#include <string>

#include "ani/video.h"
#include "ani/ui.h"
#include "ani/ui/filebrowser.h"
#include "ani/ui/toggle.h"
#include "ani/ui/volume.h"

static bool s_inline_video = true;
static char s_video_path[256] = "Lana-Del-Rey.mp4";
static std::string s_active_path = "Lana-Del-Rey.mp4";
static std::unique_ptr<ani::video::Player> s_player;
static bool s_playing = true;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(40, 110), ImGuiCond_FirstUseEver);
    ImGui::Begin("Video player");

    ImGui::Text("MP4 video (H.264 + AAC audio, decoded by the platform).");
    ImGui::TextDisabled("CMake: embedded name or runtime path. AIDE: runtime path only.");
    ImGui::TextDisabled("Prefixes: file: path: asset: embedded:");
    if (ImGui::InputText("Video path", s_video_path, sizeof(s_video_path))) {
        if (s_active_path != s_video_path) {
            ani::closeVideo(s_active_path.c_str());
            s_active_path = s_video_path;
            if (s_player) {
                s_player->close();
                s_player.reset();
            }
        }
    }
    ImGui::Text("Pick a runtime video");
    std::string picked;
    if (ani::ui::pickFile("Pick runtime video", picked, ".mp4")) {
        std::snprintf(s_video_path, sizeof(s_video_path), "%s", picked.c_str());
        if (s_active_path != s_video_path) {
            ani::closeVideo(s_active_path.c_str());
            s_active_path = s_video_path;
            if (s_player) {
                s_player->close();
                s_player.reset();
            }
        }
    }
    const char *source = s_active_path.c_str();

    ImGui::Checkbox("Inline video", &s_inline_video);
    ImGui::SameLine();
    if (ImGui::Button("Open separate video")) {
        ani::showVideo(source, 200.0f, 0.0f, true);
    }
    ImGui::SameLine();
    if (ImGui::Button("Close separate video")) {
        ani::closeVideo(source);
    }

    if (s_inline_video) {
        ani::showVideo(source, 200.0f, 0.0f, false);
    }
    float sourceVolume = ani::videoVolume(source);
    if (ani::ui::volumeControl("Video volume", &sourceVolume)) {
        ani::setVideoVolume(source, sourceVolume);
    }
    ImGui::TextDisabled("Volume: %.0f%%", sourceVolume * 100.0f);

    ImGui::Separator();
    ImGui::Text("Class-based video::Player");
    if (ImGui::Button("Open player")) {
        if (!s_player) {
            s_player = std::make_unique<ani::video::Player>(source, 160.0f, 0.0f, true);
            s_playing = true;
        }
        s_player->show();
    }
    ImGui::SameLine();
    if (ani::ui::toggle("Playing", &s_playing)) {
        if (s_player) {
            if (s_playing) {
                s_player->play();
            } else {
                s_player->pause();
            }
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Show(false)")) {
        if (s_player) {
            s_player->show(false);
        }
    }
    if (ImGui::Button("Audio on")) {
        if (s_player) {
            s_player->audioOn();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Audio off")) {
        if (s_player) {
            s_player->audioOff();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Close player")) {
        if (s_player) {
            s_player->close();
            s_player.reset();
        }
        s_playing = false;
    }
    if (s_player) {
        float playerVolume = s_player->volume();
        if (ani::ui::volumeControl("Player volume", &playerVolume)) {
            s_player->setVolume(playerVolume);
        }
        ImGui::SameLine();
        if (ImGui::Button("Vol -")) {
            s_player->volumeDown();
        }
        ImGui::SameLine();
        if (ImGui::Button("Vol +")) {
            s_player->volumeUp();
        }
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();
}
