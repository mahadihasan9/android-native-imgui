/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/log.h"
#include "ani/timer.h"
#include "ani/ui.h"
#include "ani/ui/notify.h"

static ani::Timer s_cooldown(5.0f);
static ani::TimerId s_delayed = ani::kInvalidTimer;
static ani::TimerId s_loop = ani::kInvalidTimer;
static int s_ticks = 0;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(60, 100), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(540, 560), ImGuiCond_FirstUseEver);
    ImGui::Begin("Timers");

    ImGui::TextDisabled("ONE-SHOT DELAY");
    if (ImGui::Button("Notify after 3s")) {
        s_delayed = ani::after(3000, [] {
            ani::notify("3 seconds passed!", NotifyType::Success);
        });
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel one-shot")) {
        ani::cancelTimer(s_delayed);
        s_delayed = ani::kInvalidTimer;
    }
    ImGui::Text("Active: %s",
                ani::timerActive(s_delayed) ? "yes" : "no");

    ImGui::Separator();
    ImGui::TextDisabled("REPEATING INTERVAL");
    if (ImGui::Button("Start 2s loop")) {
        if (!ani::timerActive(s_loop)) {
            s_loop = ani::every(2000, [] {
                ++s_ticks;
                ani::LOGI("Timer tick %d", s_ticks);
            });
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Stop loop")) {
        ani::cancelTimer(s_loop);
        s_loop = ani::kInvalidTimer;
    }
    ImGui::Text("Active: %s   Ticks: %d",
                ani::timerActive(s_loop) ? "yes" : "no", s_ticks);

    ImGui::Separator();
    ImGui::TextDisabled("COUNTDOWN HELPER");
    if (ImGui::Button("Start 5s")) {
        s_cooldown.start();
    }
    ImGui::SameLine();
    if (ImGui::Button("Pause")) {
        s_cooldown.pause();
    }
    ImGui::SameLine();
    if (ImGui::Button("Resume")) {
        s_cooldown.resume();
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset")) {
        s_cooldown.reset();
    }

    if (s_cooldown.finished()) {
        ImGui::Text("Cooldown finished!");
    } else if (s_cooldown.paused()) {
        ImGui::Text("Paused: %.1f s remaining", s_cooldown.remaining());
    } else if (s_cooldown.running()) {
        ImGui::Text("Remaining: %.1f s", s_cooldown.remaining());
    } else {
        ImGui::TextDisabled("Idle");
    }
    ImGui::ProgressBar(s_cooldown.progress(), ImVec2(360.0f, 0.0f));

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();
}
