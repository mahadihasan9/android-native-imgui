/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>

#include "ani/ui.h"

static const char *kKeys[12] = {
    "1", "2", "3",
    "4", "5", "6",
    "7", "8", "9",
    "*", "0", "#"
};

static bool s_playing = false;
static float s_timeLeft = 30.0f;
static int s_score = 0;
static int s_best = 0;
static int s_target = 0;
static char s_last = '-';
static float s_flash = 0.0f;
static bool s_flashGood = true;
static unsigned int s_rng = 0x2c1b3c6du;

static unsigned int nextRand() {
    s_rng = s_rng * 1664525u + 1013904223u;
    return (s_rng >> 16) & 0x7fffu;
}

static void pickTarget() {
    int next = s_target;
    for (int tries = 0; tries < 12; ++tries) {
        next = static_cast<int>(nextRand() % 12u);
        if (next != s_target) {
            break;
        }
    }
    s_target = next;
}

static void resetGame() {
    s_playing = true;
    s_timeLeft = 30.0f;
    s_score = 0;
    s_target = static_cast<int>(nextRand() % 12u);
    s_last = '-';
    s_flash = 0.0f;
    s_flashGood = true;
}

static void pressKey(int index) {
    if (!s_playing) {
        return;
    }
    s_last = kKeys[index][0];
    if (index == s_target) {
        ++s_score;
        if (s_score > s_best) {
            s_best = s_score;
        }
        s_flashGood = true;
        s_flash = 0.28f;
        pickTarget();
    } else {
        s_timeLeft -= 1.5f;
        if (s_timeLeft < 0.0f) {
            s_timeLeft = 0.0f;
        }
        s_flashGood = false;
        s_flash = 0.28f;
    }
}

static void updateGame(float dt) {
    if (s_flash > 0.0f) {
        s_flash -= dt;
        if (s_flash < 0.0f) {
            s_flash = 0.0f;
        }
    }
    if (!s_playing) {
        return;
    }
    s_timeLeft -= dt;
    if (s_timeLeft <= 0.0f) {
        s_timeLeft = 0.0f;
        s_playing = false;
        if (s_score > s_best) {
            s_best = s_score;
        }
    }
}

void ui_main() {
    float dt = ImGui::GetIO().DeltaTime;
    if (dt < 0.0f) {
        dt = 0.0f;
    }
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    updateGame(dt);

    ImGui::SetNextWindowPos(ImVec2(60, 60), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(460, 640), ImGuiCond_FirstUseEver);
    ImGui::Begin("Keypad Game");

    ImGui::TextDisabled("Tap the key shown on the phone screen before time runs out");
    ImGui::Spacing();

    const float phoneW = 332.0f;
    float centerX = (ImGui::GetWindowWidth() - phoneW) * 0.5f;
    if (centerX < ImGui::GetCursorStartPos().x) {
        centerX = ImGui::GetCursorStartPos().x;
    }
    ImGui::SetCursorPosX(centerX);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 22.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 2.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.13f, 0.19f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.32f, 0.38f, 0.48f, 1.0f));
    ImGui::BeginChild("##phone_body", ImVec2(phoneW, 452.0f), true, ImGuiWindowFlags_NoScrollbar);
    ImDrawList *childDraw = ImGui::GetWindowDrawList();
    ImVec2 bodyStart = ImGui::GetCursorScreenPos();
    float innerW = ImGui::GetContentRegionAvail().x;
    float screenW = innerW - 16.0f;
    if (screenW < 200.0f) {
        screenW = 200.0f;
    }
    float screenH = 118.0f;
    float screenX = bodyStart.x + 8.0f;
    float screenY = bodyStart.y;
    ImVec2 screenA(screenX, screenY);
    ImVec2 screenB(screenX + screenW, screenY + screenH);
    ImU32 borderColor = IM_COL32(80, 130, 90, 255);
    if (s_flash > 0.0f) {
        borderColor = s_flashGood ? IM_COL32(120, 255, 150, 255) : IM_COL32(255, 90, 90, 255);
    }
    childDraw->AddRectFilled(screenA, screenB, IM_COL32(18, 40, 28, 255), 7.0f);
    childDraw->AddRect(screenA, screenB, borderColor, 7.0f, 0, 3.0f);

    char buf[96];
    ImU32 lcdText = IM_COL32(130, 255, 160, 255);
    std::snprintf(buf, sizeof(buf), "TARGET: %s", kKeys[s_target]);
    childDraw->AddText(ImGui::GetFont(), 28.0f, ImVec2(screenX + 14.0f, screenY + 8.0f), lcdText, buf);
    std::snprintf(buf, sizeof(buf), "SCORE %d    TIME %.1f", s_score, s_timeLeft);
    childDraw->AddText(ImGui::GetFont(), 17.0f, ImVec2(screenX + 14.0f, screenY + 48.0f), lcdText, buf);
    std::snprintf(buf, sizeof(buf), "BEST %d    LAST %c", s_best, s_last);
    childDraw->AddText(ImGui::GetFont(), 16.0f, ImVec2(screenX + 14.0f, screenY + 72.0f), IM_COL32(105, 220, 135, 255), buf);
    if (s_playing) {
        childDraw->AddText(ImGui::GetFont(), 14.0f, ImVec2(screenX + 14.0f, screenY + 94.0f), IM_COL32(105, 220, 135, 255), "PRESS MATCHING KEY");
    } else if (s_timeLeft <= 0.0f && s_score > 0) {
        childDraw->AddText(ImGui::GetFont(), 14.0f, ImVec2(screenX + 14.0f, screenY + 94.0f), IM_COL32(255, 130, 130, 255), "TIME UP - PRESS START");
    } else {
        childDraw->AddText(ImGui::GetFont(), 14.0f, ImVec2(screenX + 14.0f, screenY + 94.0f), IM_COL32(105, 220, 135, 255), "READY - PRESS START");
    }
    ImGui::Dummy(ImVec2(innerW, screenH + 8.0f));

    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.24f, 0.31f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.28f, 0.34f, 0.44f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.16f, 0.50f, 0.32f, 1.0f));
    const float keyW = 82.0f;
    const float keyH = 50.0f;
    const float gap = 12.0f;
    float padX = (ImGui::GetWindowWidth() - (3.0f * keyW + 2.0f * gap)) * 0.5f;
    if (padX < 4.0f) {
        padX = 4.0f;
    }
    for (int row = 0; row < 4; ++row) {
        ImGui::SetCursorPosX(padX);
        for (int col = 0; col < 3; ++col) {
            int index = row * 3 + col;
            if (col > 0) {
                ImGui::SameLine(0.0f, gap);
            }
            ImGui::PushID(index);
            if (ImGui::Button(kKeys[index], ImVec2(keyW, keyH))) {
                pressKey(index);
            }
            ImGui::PopID();
        }
        ImGui::Dummy(ImVec2(0.0f, 4.0f));
    }
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar();
    ImGui::EndChild();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);

    ImGui::Spacing();
    if (ImGui::Button(s_playing ? "Restart" : "Start", ImVec2(130.0f, 42.0f))) {
        resetGame();
    }
    ImGui::SameLine();
    if (ImGui::Button("Exit", ImVec2(100.0f, 42.0f))) {
        ani::requestExit();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("Best: %d", s_best);

    ImGui::End();
}
