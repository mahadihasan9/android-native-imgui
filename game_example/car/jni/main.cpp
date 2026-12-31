/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cmath>
#include <cstdio>

#include "ani/ui.h"
#include "ani/ui/wheel.h"

static const int kMaxCars = 8;
static const int kLanes = 3;

static bool s_started = false;
static bool s_over = false;
static bool s_paused = false;
static int s_lane = 1;
static float s_carX = 0.0f;
static float s_dist = 0.0f;
static float s_best = 0.0f;
static float s_speed = 200.0f;
static float s_spawnTimer = 0.7f;
static float s_viewW = 400.0f;
static int s_enemyLane[kMaxCars];
static float s_enemyY[kMaxCars];
static bool s_enemyOn[kMaxCars];
static unsigned int s_rng = 0x7f4a7c15u;

static unsigned int nextRand() {
    s_rng = s_rng * 1664525u + 1013904223u;
    return (s_rng >> 16) & 0x7fffu;
}

static float laneCenter(int lane) {
    float laneW = s_viewW / static_cast<float>(kLanes);
    return laneW * (static_cast<float>(lane) + 0.5f);
}

static void resetGame() {
    s_started = true;
    s_over = false;
    s_paused = false;
    s_lane = 1;
    s_carX = laneCenter(s_lane);
    s_dist = 0.0f;
    s_speed = 200.0f;
    s_spawnTimer = 0.7f;
    for (int i = 0; i < kMaxCars; ++i) {
        s_enemyOn[i] = false;
        s_enemyLane[i] = 0;
        s_enemyY[i] = 0.0f;
    }
}

static void changeLane(int delta) {
    if (s_over || s_paused) {
        return;
    }
    if (!s_started) {
        resetGame();
    }
    s_lane += delta;
    if (s_lane < 0) {
        s_lane = 0;
    }
    if (s_lane >= kLanes) {
        s_lane = kLanes - 1;
    }
}

static void changeLaneTo(int lane) {
    if (s_over || s_paused) {
        return;
    }
    if (lane < 0) {
        lane = 0;
    }
    if (lane >= kLanes) {
        lane = kLanes - 1;
    }
    if (!s_started) {
        resetGame();
    }
    s_lane = lane;
}

static void togglePause() {
    if (s_started && !s_over) {
        s_paused = !s_paused;
    }
}

static void updateGame(float dt, float canvasH) {
    if (!s_started || s_over || s_paused) {
        return;
    }
    s_speed += dt * 7.0f;
    if (s_speed > 430.0f) {
        s_speed = 430.0f;
    }
    s_dist += s_speed * dt * 0.05f;

    float laneW = s_viewW / static_cast<float>(kLanes);
    float carW = laneW * 0.42f;
    float carH = carW * 1.62f;
    float scaleH = canvasH / 390.0f;
    float speedPx = s_speed * scaleH;

    float targetX = laneCenter(s_lane);
    s_carX += (targetX - s_carX) * (dt * 13.0f);
    if (std::fabs(targetX - s_carX) < 0.5f) {
        s_carX = targetX;
    }

    s_spawnTimer -= dt;
    if (s_spawnTimer <= 0.0f) {
        int lane = static_cast<int>(nextRand() % static_cast<unsigned int>(kLanes));
        bool blocked = false;
        for (int i = 0; i < kMaxCars; ++i) {
            if (s_enemyOn[i] && s_enemyLane[i] == lane && s_enemyY[i] < carH * 2.0f) {
                blocked = true;
            }
        }
        if (!blocked) {
            for (int i = 0; i < kMaxCars; ++i) {
                if (!s_enemyOn[i]) {
                    s_enemyOn[i] = true;
                    s_enemyLane[i] = lane;
                    s_enemyY[i] = -carH - 12.0f;
                    break;
                }
            }
            float spread = 200.0f + static_cast<float>(nextRand() % 140u);
            s_spawnTimer = carH * spread / 100.0f / speedPx;
        } else {
            s_spawnTimer = 0.15f;
        }
    }

    float playerY = canvasH - carH - canvasH * 0.07f;
    for (int i = 0; i < kMaxCars; ++i) {
        if (!s_enemyOn[i]) {
            continue;
        }
        s_enemyY[i] += speedPx * dt;
        if (s_enemyY[i] > canvasH + 30.0f) {
            s_enemyOn[i] = false;
            continue;
        }
        float enemyX = laneCenter(s_enemyLane[i]);
        float px0 = s_carX - carW * 0.42f;
        float px1 = s_carX + carW * 0.42f;
        float py0 = playerY + carH * 0.08f;
        float py1 = playerY + carH * 0.92f;
        float ex0 = enemyX - carW * 0.42f;
        float ex1 = enemyX + carW * 0.42f;
        float ey0 = s_enemyY[i] + carH * 0.08f;
        float ey1 = s_enemyY[i] + carH * 0.92f;
        if (ex1 > px0 && ex0 < px1 && ey1 > py0 && ey0 < py1) {
            s_over = true;
            s_paused = false;
            if (s_dist > s_best) {
                s_best = s_dist;
            }
        }
    }
}

static void drawTextAt(ImDrawList *draw, float size, ImVec2 pos, ImU32 col, const char *text) {
    draw->AddText(ImGui::GetFont(), size, pos, col, text);
}

static void drawTextCentered(ImDrawList *draw, float size, float cx, float y, ImU32 col, const char *text) {
    ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    draw->AddText(ImGui::GetFont(), size, ImVec2(cx - ts.x * 0.5f, y), col, text);
}

static void drawPill(ImDrawList *draw, ImVec2 pos, float fontSize, const char *text, ImU32 bg, ImU32 fg, float scale) {
    ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text);
    float padX = 9.0f * scale;
    float padY = 4.0f * scale;
    ImVec2 a = pos;
    ImVec2 b(pos.x + ts.x + padX * 2.0f, pos.y + ts.y + padY * 2.0f);
    draw->AddRectFilled(a, b, bg, (b.y - a.y) * 0.5f);
    draw->AddRect(a, b, IM_COL32(255, 255, 255, 28), (b.y - a.y) * 0.5f, 0, 1.0f);
    draw->AddText(ImGui::GetFont(), fontSize, ImVec2(a.x + padX, a.y + padY), fg, text);
}

static void drawCar(ImDrawList *draw, float x, float y, float w, float h, ImU32 body, bool player) {
    float rad = w * 0.20f;
    draw->AddRectFilled(ImVec2(x + w * 0.09f, y + h * 0.04f), ImVec2(x + w * 1.09f, y + h * 1.04f), IM_COL32(0, 0, 0, 85), rad);
    float ww = w * 0.13f;
    float wh = h * 0.17f;
    float wy1 = y + h * 0.15f;
    float wy2 = y + h * 0.68f;
    draw->AddRectFilled(ImVec2(x - ww * 0.55f, wy1), ImVec2(x + ww * 0.65f, wy1 + wh), IM_COL32(14, 16, 20, 255), ww * 0.35f);
    draw->AddRectFilled(ImVec2(x + w - ww * 0.65f, wy1), ImVec2(x + w + ww * 0.55f, wy1 + wh), IM_COL32(14, 16, 20, 255), ww * 0.35f);
    draw->AddRectFilled(ImVec2(x - ww * 0.55f, wy2), ImVec2(x + ww * 0.65f, wy2 + wh), IM_COL32(14, 16, 20, 255), ww * 0.35f);
    draw->AddRectFilled(ImVec2(x + w - ww * 0.65f, wy2), ImVec2(x + w + ww * 0.55f, wy2 + wh), IM_COL32(14, 16, 20, 255), ww * 0.35f);
    draw->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), body, rad);
    draw->AddRectFilled(ImVec2(x + w * 0.06f, y + h * 0.03f), ImVec2(x + w * 0.94f, y + h * 0.28f), IM_COL32(255, 255, 255, 30), rad * 0.8f);
    draw->AddQuadFilled(ImVec2(x + w * 0.18f, y + h * 0.19f), ImVec2(x + w * 0.82f, y + h * 0.19f), ImVec2(x + w * 0.74f, y + h * 0.35f), ImVec2(x + w * 0.26f, y + h * 0.35f), IM_COL32(36, 58, 86, 235));
    draw->AddLine(ImVec2(x + w * 0.22f, y + h * 0.21f), ImVec2(x + w * 0.78f, y + h * 0.21f), IM_COL32(150, 205, 240, 110), 1.5f);
    draw->AddRectFilled(ImVec2(x + w * 0.22f, y + h * 0.38f), ImVec2(x + w * 0.78f, y + h * 0.62f), IM_COL32(255, 255, 255, 22), rad * 0.5f);
    draw->AddQuadFilled(ImVec2(x + w * 0.27f, y + h * 0.65f), ImVec2(x + w * 0.73f, y + h * 0.65f), ImVec2(x + w * 0.80f, y + h * 0.80f), ImVec2(x + w * 0.20f, y + h * 0.80f), IM_COL32(28, 44, 66, 220));
    if (player) {
        draw->AddRectFilled(ImVec2(x + w * 0.42f, y + h * 0.04f), ImVec2(x + w * 0.46f, y + h * 0.94f), IM_COL32(255, 246, 236, 220), 2.0f);
        draw->AddRectFilled(ImVec2(x + w * 0.54f, y + h * 0.04f), ImVec2(x + w * 0.58f, y + h * 0.94f), IM_COL32(255, 246, 236, 220), 2.0f);
        draw->AddRectFilled(ImVec2(x - w * 0.04f, y + h * 0.93f), ImVec2(x + w * 1.04f, y + h * 0.99f), IM_COL32(26, 30, 38, 255), 3.0f);
    }
    draw->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(0, 0, 0, 80), rad, 0, 1.5f);
    float spareY = player ? (y + h * 0.855f) : (y + h * 0.145f);
    draw->AddCircleFilled(ImVec2(x + w * 0.5f, spareY), w * 0.135f, IM_COL32(16, 18, 22, 255), 18);
    draw->AddCircle(ImVec2(x + w * 0.5f, spareY), w * 0.135f, IM_COL32(190, 200, 212, 200), 18, 1.5f);
    draw->AddCircleFilled(ImVec2(x + w * 0.5f, spareY), w * 0.068f, IM_COL32(126, 136, 148, 255), 14);
    draw->AddCircleFilled(ImVec2(x + w * 0.5f, spareY), w * 0.026f, IM_COL32(34, 38, 44, 255), 10);
    float lightW = w * 0.20f;
    float lightH = h * 0.045f;
    float topLightY = y + h * 0.015f;
    float botLightY = y + h * 0.945f;
    ImU32 head = IM_COL32(255, 244, 184, 255);
    ImU32 tail = IM_COL32(255, 74, 74, 255);
    ImU32 topCol = player ? head : tail;
    ImU32 botCol = player ? tail : head;
    draw->AddRectFilled(ImVec2(x + w * 0.10f, topLightY), ImVec2(x + w * 0.10f + lightW, topLightY + lightH), topCol, 2.0f);
    draw->AddRectFilled(ImVec2(x + w * 0.90f - lightW, topLightY), ImVec2(x + w * 0.90f, topLightY + lightH), topCol, 2.0f);
    draw->AddRectFilled(ImVec2(x + w * 0.10f, botLightY), ImVec2(x + w * 0.10f + lightW, botLightY + lightH), botCol, 2.0f);
    draw->AddRectFilled(ImVec2(x + w * 0.90f - lightW, botLightY), ImVec2(x + w * 0.90f, botLightY + lightH), botCol, 2.0f);
}

static bool laneButton(const char *id, const char *label, bool leftArrow, ImVec2 size, float fontSize) {
    bool clicked = ImGui::InvisibleButton(id, size);
    bool hovered = ImGui::IsItemHovered();
    bool active = ImGui::IsItemActive();
    ImVec2 a = ImGui::GetItemRectMin();
    ImVec2 b = ImGui::GetItemRectMax();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    float rad = size.y * 0.28f;
    ImU32 bg = IM_COL32(30, 92, 150, 255);
    if (active) {
        bg = IM_COL32(64, 158, 232, 255);
    } else if (hovered) {
        bg = IM_COL32(42, 118, 188, 255);
    }
    draw->AddRectFilled(ImVec2(a.x, a.y + 2.0f), ImVec2(b.x, b.y + 2.0f), IM_COL32(0, 0, 0, 70), rad);
    draw->AddRectFilled(a, b, bg, rad);
    draw->AddRect(a, b, IM_COL32(255, 255, 255, 110), rad, 0, 2.0f);
    ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, label);
    float cy = (a.y + b.y) * 0.5f;
    float tri = size.y * 0.20f;
    float textCx = (a.x + b.x) * 0.5f + (leftArrow ? tri * 0.55f : -tri * 0.55f);
    draw->AddText(ImGui::GetFont(), fontSize, ImVec2(textCx - ts.x * 0.5f, cy - ts.y * 0.5f), IM_COL32(255, 255, 255, 255), label);
    float triCx = textCx + (leftArrow ? -ts.x * 0.5f - tri * 1.25f : ts.x * 0.5f + tri * 1.25f);
    if (leftArrow) {
        draw->AddTriangleFilled(ImVec2(triCx - tri * 0.55f, cy), ImVec2(triCx + tri * 0.55f, cy - tri * 0.75f), ImVec2(triCx + tri * 0.55f, cy + tri * 0.75f), IM_COL32(255, 255, 255, 255));
    } else {
        draw->AddTriangleFilled(ImVec2(triCx + tri * 0.55f, cy), ImVec2(triCx - tri * 0.55f, cy - tri * 0.75f), ImVec2(triCx - tri * 0.55f, cy + tri * 0.75f), IM_COL32(255, 255, 255, 255));
    }
    return clicked;
}

void ui_main() {
    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_A)) {
        changeLane(-1);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_D)) {
        changeLane(1);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_1)) {
        changeLaneTo(0);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_2)) {
        changeLaneTo(1);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_3)) {
        changeLaneTo(2);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_P) || ImGui::IsKeyPressed(ImGuiKey_Space)) {
        togglePause();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_R)) {
        resetGame();
    }

    ImVec2 disp = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(disp.x * 0.03f, disp.y * 0.07f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(disp.x * 0.94f, disp.y * 0.85f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Car Traffic");

    float winW = ImGui::GetWindowWidth();
    float winH = ImGui::GetWindowHeight();
    float scale = winW / 480.0f;
    float scaleY = winH / 700.0f;
    if (scaleY < scale) {
        scale = scaleY;
    }
    if (scale < 0.6f) {
        scale = 0.6f;
    }
    if (scale > 2.6f) {
        scale = 2.6f;
    }
    ImGui::SetWindowFontScale(scale);

    float btnH = 40.0f * scale;
    if (ImGui::Button(s_over ? "Restart" : (s_started ? "Restart" : "Start"), ImVec2(112.0f * scale, btnH))) {
        resetGame();
    }
    ImGui::SameLine();
    if (ImGui::Button(s_paused ? "Resume" : "Pause", ImVec2(104.0f * scale, btnH))) {
        togglePause();
    }
    ImGui::SameLine();
    if (ImGui::Button("Exit", ImVec2(86.0f * scale, btnH))) {
        ani::requestExit();
    }

    float avail = ImGui::GetContentRegionAvail().x;
    if (avail < 200.0f) {
        avail = 200.0f;
    }
    float availH = ImGui::GetContentRegionAvail().y;
    float reserveH = 204.0f * scale;
    float canvasH = availH - reserveH;
    if (canvasH < 220.0f * scale) {
        canvasH = 220.0f * scale;
    }
    if (canvasH > 700.0f * scale) {
        canvasH = 700.0f * scale;
    }

    ImGui::InvisibleButton("##car_canvas", ImVec2(avail, canvasH));
    bool canvasClicked = ImGui::IsItemClicked();
    ImVec2 p0 = ImGui::GetItemRectMin();
    ImVec2 p1(p0.x + avail, p0.y + canvasH);

    float sideW = 10.0f * scale;
    float roadX0 = p0.x + sideW;
    float roadX1 = p1.x - sideW;
    float roadW = roadX1 - roadX0;
    s_viewW = roadW;
    float laneW = roadW / static_cast<float>(kLanes);
    if (s_carX <= 0.0f || s_carX > roadW || std::fabs(s_carX - laneCenter(s_lane)) > roadW * 0.45f) {
        s_carX = laneCenter(s_lane);
    }

    if (canvasClicked) {
        float mouseX = ImGui::GetIO().MousePos.x;
        float rel = mouseX - roadX0;
        if (rel < roadW * 0.5f) {
            changeLane(-1);
        } else {
            changeLane(1);
        }
    }

    float dt = ImGui::GetIO().DeltaTime;
    if (dt < 0.0f) {
        dt = 0.0f;
    }
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    updateGame(dt, canvasH);

    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(p0, p1, IM_COL32(22, 26, 32, 255), 10.0f * scale);

    draw->AddRectFilledMultiColor(p0, ImVec2(roadX0, p1.y),
        IM_COL32(28, 66, 48, 255), IM_COL32(28, 66, 48, 255),
        IM_COL32(34, 84, 58, 255), IM_COL32(34, 84, 58, 255));
    draw->AddRectFilledMultiColor(ImVec2(roadX1, p0.y), p1,
        IM_COL32(28, 66, 48, 255), IM_COL32(28, 66, 48, 255),
        IM_COL32(34, 84, 58, 255), IM_COL32(34, 84, 58, 255));

    float grassSpan = canvasH + 80.0f;
    for (int side = 0; side < 2; ++side) {
        float baseX = (side == 0) ? p0.x + sideW * 0.5f : roadX1 + sideW * 0.5f;
        for (int i = 0; i < 7; ++i) {
            float raw = std::fmod(s_dist * 8.0f * scale + static_cast<float>(i) * 86.0f * scale, grassSpan);
            if (raw < 0.0f) {
                raw += grassSpan;
            }
            float gy = p0.y - 40.0f + raw;
            ImU32 treeCol = (i % 2 == 0) ? IM_COL32(18, 54, 38, 255) : IM_COL32(46, 104, 70, 255);
            draw->AddCircleFilled(ImVec2(baseX, gy), 10.0f * scale, treeCol, 14);
            draw->AddCircleFilled(ImVec2(baseX - 3.0f * scale, gy - 3.0f * scale), 4.0f * scale, IM_COL32(76, 138, 92, 200), 10);
        }
    }

    draw->AddRectFilledMultiColor(ImVec2(roadX0, p0.y), ImVec2(roadX1, p1.y),
        IM_COL32(36, 40, 48, 255), IM_COL32(38, 42, 50, 255),
        IM_COL32(46, 50, 60, 255), IM_COL32(44, 48, 58, 255));
    draw->AddRectFilled(ImVec2(roadX0, p0.y), ImVec2(roadX0 + laneW, p1.y), IM_COL32(255, 255, 255, 5));
    draw->AddRectFilled(ImVec2(roadX0 + laneW * 2.0f, p0.y), ImVec2(roadX1, p1.y), IM_COL32(255, 255, 255, 5));

    float edgeW = 4.0f * scale;
    ImU32 edgeCol = IM_COL32(246, 222, 96, 220);
    draw->AddRectFilled(ImVec2(roadX0, p0.y), ImVec2(roadX0 + edgeW, p1.y), edgeCol);
    draw->AddRectFilled(ImVec2(roadX1 - edgeW, p0.y), ImVec2(roadX1, p1.y), edgeCol);
    draw->AddLine(ImVec2(roadX0, p0.y), ImVec2(roadX0, p1.y), IM_COL32(255, 255, 255, 200), 1.5f * scale);
    draw->AddLine(ImVec2(roadX1, p0.y), ImVec2(roadX1, p1.y), IM_COL32(255, 255, 255, 200), 1.5f * scale);

    float cycle = 54.0f * scale;
    float dashLen = 28.0f * scale;
    float dashOffset = std::fmod(s_dist * 6.5f * scale, cycle);
    if (dashOffset < 0.0f) {
        dashOffset += cycle;
    }
    for (int lane = 1; lane < kLanes; ++lane) {
        float lx = roadX0 + laneW * static_cast<float>(lane);
        for (float y = p0.y - cycle + dashOffset; y < p1.y; y += cycle) {
            float y0 = y;
            float y1 = y + dashLen;
            if (y1 < p0.y || y0 > p1.y) {
                continue;
            }
            if (y0 < p0.y) {
                y0 = p0.y;
            }
            if (y1 > p1.y) {
                y1 = p1.y;
            }
            draw->AddRectFilled(ImVec2(lx - 2.0f * scale, y0), ImVec2(lx + 2.0f * scale, y1), IM_COL32(238, 240, 244, 190), 1.5f * scale);
        }
    }

    float laneWLocal = roadW / static_cast<float>(kLanes);
    float carW = laneWLocal * 0.42f;
    float carH = carW * 1.62f;
    const ImU32 enemyColors[4] = {
        IM_COL32(240, 176, 62, 255),
        IM_COL32(164, 124, 240, 255),
        IM_COL32(74, 190, 236, 255),
        IM_COL32(226, 230, 238, 255)
    };
    for (int i = 0; i < kMaxCars; ++i) {
        if (!s_enemyOn[i]) {
            continue;
        }
        float cx = roadX0 + laneCenter(s_enemyLane[i]);
        drawCar(draw, cx - carW * 0.5f, p0.y + s_enemyY[i], carW, carH, enemyColors[i % 4], false);
    }

    float playerY = canvasH - carH - canvasH * 0.07f;
    drawCar(draw, roadX0 + s_carX - carW * 0.5f, p0.y + playerY, carW, carH, IM_COL32(236, 68, 78, 255), true);

    float hudFont = 15.0f * scale;
    char buf[128];
    std::snprintf(buf, sizeof(buf), "SCORE %d", static_cast<int>(s_dist));
    drawPill(draw, ImVec2(p0.x + 10.0f * scale, p0.y + 10.0f * scale), hudFont, buf, IM_COL32(10, 14, 22, 170), IM_COL32(246, 249, 252, 255), scale);
    std::snprintf(buf, sizeof(buf), "BEST %d", static_cast<int>(s_best));
    ImVec2 bestTs = ImGui::GetFont()->CalcTextSizeA(hudFont, FLT_MAX, 0.0f, buf);
    drawPill(draw, ImVec2(p0.x + 20.0f * scale + bestTs.x + 18.0f * scale, p0.y + 10.0f * scale), hudFont, buf, IM_COL32(10, 14, 22, 150), IM_COL32(180, 205, 228, 255), scale);
    std::snprintf(buf, sizeof(buf), "SPEED %d", static_cast<int>(s_speed));
    ImVec2 speedTs = ImGui::GetFont()->CalcTextSizeA(hudFont, FLT_MAX, 0.0f, buf);
    drawPill(draw, ImVec2(p1.x - 10.0f * scale - speedTs.x - 18.0f * scale, p0.y + 10.0f * scale), hudFont, buf, IM_COL32(10, 14, 22, 150), IM_COL32(255, 214, 120, 255), scale);

    if (!s_started && !s_over) {
        draw->AddRectFilled(p0, p1, IM_COL32(6, 10, 16, 130), 10.0f * scale);
        float cx = (p0.x + p1.x) * 0.5f;
        float cy = p0.y + canvasH * 0.5f;
        drawTextCentered(draw, 28.0f * scale, cx, cy - 64.0f * scale, IM_COL32(255, 255, 255, 255), "CAR TRAFFIC");
        drawTextCentered(draw, 16.0f * scale, cx, cy - 20.0f * scale, IM_COL32(200, 224, 244, 235), "Dodge traffic, change lanes");
        drawTextCentered(draw, 14.0f * scale, cx, cy + 10.0f * scale, IM_COL32(170, 198, 222, 220), "Tap left / right or press Start");
    }
    if (s_paused && !s_over) {
        draw->AddRectFilled(p0, p1, IM_COL32(6, 10, 16, 150), 10.0f * scale);
        drawTextCentered(draw, 28.0f * scale, (p0.x + p1.x) * 0.5f, p0.y + canvasH * 0.5f - 18.0f * scale, IM_COL32(255, 224, 140, 255), "PAUSED");
    }
    if (s_over) {
        draw->AddRectFilled(p0, p1, IM_COL32(6, 10, 16, 160), 10.0f * scale);
        float cx = (p0.x + p1.x) * 0.5f;
        float cy = p0.y + canvasH * 0.5f;
        drawTextCentered(draw, 28.0f * scale, cx, cy - 54.0f * scale, IM_COL32(255, 112, 112, 255), "CRASHED!");
        std::snprintf(buf, sizeof(buf), "Score %d   Best %d", static_cast<int>(s_dist), static_cast<int>(s_best));
        drawTextCentered(draw, 17.0f * scale, cx, cy - 10.0f * scale, IM_COL32(238, 244, 250, 240), buf);
        drawTextCentered(draw, 14.0f * scale, cx, cy + 18.0f * scale, IM_COL32(178, 204, 226, 220), "Tap Restart or press R");
    }

    float gap = 10.0f * scale;
    float padX = gap;
    float btnW = 142.0f * scale;
    ImGui::SetCursorPosX(padX);
    if (ImGui::Button("LANE 1", ImVec2(btnW, 34.0f * scale))) {
        changeLaneTo(0);
    }
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("LANE 2", ImVec2(btnW, 34.0f * scale))) {
        changeLaneTo(1);
    }
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("LANE 3", ImVec2(btnW, 34.0f * scale))) {
        changeLaneTo(2);
    }

    float arrowH = 64.0f * scale;
    float arrowW = (avail - gap) * 0.5f;
    if (laneButton("##car_left", "LEFT", true, ImVec2(arrowW, arrowH), 20.0f * scale)) {
        changeLane(-1);
    }
    ImGui::SameLine(0.0f, gap);
    if (laneButton("##car_right", "RIGHT", false, ImVec2(arrowW, arrowH), 20.0f * scale)) {
        changeLane(1);
    }

    ImGui::NewLine();
    ImGui::SetCursorPosX(padX);
    ImGui::AlignTextToFramePadding();
    ani::ui::wheelFloat("Speed", &s_speed, 120.0f, 430.0f, ImVec2(210.0f * scale, 34.0f * scale), "%.0f", 1.0f, false, ImGuiWheels::Horizontal);
    ImGui::NewLine();
    ImVec2 hintPos = ImGui::GetCursorScreenPos();
    drawTextAt(draw, 12.5f * scale, hintPos, IM_COL32(176, 200, 222, 230), "Keys: Left/A, Right/D, 1-2-3 lanes, P pause, R restart, tap sides");

    ImGui::End();
}
