/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>
#include <string>

#include "ani/audio.h"
#include "ani/ui.h"
#include "ani/ui/filebrowser.h"
#include "ani/ui/volume.h"

static char s_audio_path[256] = "Lana-Del-Rey.mp3";
static std::string s_active_path;
static char s_music_path[256] = "Lana-Del-Rey.mp3";
static char s_sound_path[256] = "click.mp3";

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(60, 120), ImGuiCond_FirstUseEver);
    ImGui::Begin("Audio player");

    ImGui::Text("MP3 audio only (MediaCodec + OpenSL ES).");
    ImGui::TextDisabled("The audio window has Play/Pause, -10s, +10s and Audio ON/OFF.");
    ImGui::TextDisabled("CMake: embedded name or runtime path. AIDE: runtime path only.");
    ImGui::InputText("MP3 path", s_audio_path, sizeof(s_audio_path));
    ImGui::Text("Pick a runtime audio file");
    std::string picked;
    if (ani::ui::pickFile("Pick runtime audio", picked, ".mp3")) {
        std::snprintf(s_audio_path, sizeof(s_audio_path), "%s", picked.c_str());
    }

    if (ImGui::Button("Show audio")) {
        s_active_path = s_audio_path;
        ani::showAudio(s_active_path.c_str());
    }
    ImGui::SameLine();
    if (ImGui::Button("Hide audio")) {
        if (!s_active_path.empty()) {
            ani::hideAudio(s_active_path.c_str());
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Close audio")) {
        if (!s_active_path.empty()) {
            ani::closeAudio(s_active_path.c_str());
        }
    }

    ImGui::Separator();
    ImGui::TextDisabled("Active: %s", s_active_path.empty() ? "(none)" : s_active_path.c_str());
    ImGui::TextDisabled("Visible: %s",
                        !s_active_path.empty() && ani::audioVisible(s_active_path.c_str()) ? "yes" : "no");
    if (!s_active_path.empty()) {
        float playerVolume = ani::audioVolume(s_active_path.c_str());
        if (ani::ui::volumeControl("Player volume", &playerVolume)) {
            ani::setAudioVolume(s_active_path.c_str(), playerVolume);
        }
    }

    ImGui::Separator();
    ImGui::Text("Music helper (ani::music)");
    ImGui::InputText("Music path", s_music_path, sizeof(s_music_path));
    if (ImGui::Button("Music play")) {
        ani::music::play(s_music_path);
    }
    ImGui::SameLine();
    if (ImGui::Button("Music pause")) {
        ani::music::toggle();
    }
    ImGui::SameLine();
    if (ImGui::Button("Music stop")) {
        ani::music::stop();
    }
    ImGui::SameLine();
    if (ImGui::Button(ani::music::muted() ? "Unmute" : "Mute")) {
        if (ani::music::muted()) {
            ani::music::unmute();
        } else {
            ani::music::mute();
        }
    }
    float musicVolume = ani::music::volume();
    if (ani::ui::volumeControl("Music volume", &musicVolume)) {
        ani::music::setVolume(musicVolume);
    }

    ImGui::Separator();
    ImGui::Text("Sound helper (ani::sound)");
    ImGui::InputText("Sound path", s_sound_path, sizeof(s_sound_path));
    if (ImGui::Button("Sound play")) {
        ani::sound::play(s_sound_path);
    }
    ImGui::SameLine();
    if (ImGui::Button("Stop all sounds")) {
        ani::sound::stopAll();
    }
    float soundVolume = ani::sound::volume();
    if (ani::ui::volumeControl("Sound volume", &soundVolume)) {
        ani::sound::setVolume(soundVolume);
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
