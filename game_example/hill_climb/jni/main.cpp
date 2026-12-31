/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cmath>
#include <cstdio>

#include "ani/ui.h"

static const int kMaxPickups = 14;
static const float kGravity = 1050.0f;
static const float kEngine = 950.0f;
static const float kBrake = 1100.0f;
static const float kMaxFwd = 370.0f;
static const float kMaxRev = 170.0f;

static bool s_started = false;
static bool s_over = false;
static bool s_crash = false;
static bool s_grounded = true;
static float s_x = 0.0f;
static float s_y = 0.0f;
static float s_vx = 0.0f;
static float s_vy = 0.0f;
static float s_vt = 0.0f;
static float s_angle = 0.0f;
static float s_angVel = 0.0f;
static float s_wheelSpin = 0.0f;
static float s_fuel = 100.0f;
static float s_airTime = 0.0f;
static float s_airBonus = 0.0f;
static int s_coins = 0;
static int s_best = 0;
static float s_nextSpawnX = 320.0f;
static int s_spawnIndex = 0;
static float s_pickupX[kMaxPickups];
static int s_pickupType[kMaxPickups];
static bool s_pickupOn[kMaxPickups];
static unsigned int s_rng = 0x51f15e5du;

static unsigned int nextRand() {
    s_rng = s_rng * 1664525u + 1013904223u;
    return (s_rng >> 16) & 0x7fffu;
}

static float terrainHeight(float wx) {
    float p = std::fmod(wx, 820.0f);
    if (p < 0.0f) {
        p += 820.0f;
    }
    float d = (p - 360.0f) / 46.0f;
    float bump = 34.0f * std::exp(-d * d);
    float h = 74.0f + 46.0f * std::sin(wx * 0.0042f)
            + 22.0f * std::sin(wx * 0.0095f + 1.1f)
            + 6.0f * std::sin(wx * 0.0300f + 0.5f) + bump;
    if (h < 6.0f) {
        h = 6.0f;
    }
    return h;
}

static float terrainSlope(float wx) {
    return terrainHeight(wx + 0.5f) - terrainHeight(wx - 0.5f);
}

static float groundY(float wx) {
    return -terrainHeight(wx);
}

static int currentScore() {
    return s_coins * 10 + static_cast<int>(s_x / 45.0f) + static_cast<int>(s_airBonus);
}

static void resetGame() {
    s_started = true;
    s_over = false;
    s_crash = false;
    s_grounded = true;
    s_x = 0.0f;
    s_y = groundY(0.0f);
    s_vx = 0.0f;
    s_vy = 0.0f;
    s_vt = 0.0f;
    s_angle = -std::atan(terrainSlope(0.0f));
    s_angVel = 0.0f;
    s_wheelSpin = 0.0f;
    s_fuel = 100.0f;
    s_airTime = 0.0f;
    s_airBonus = 0.0f;
    s_coins = 0;
    s_nextSpawnX = 320.0f;
    s_spawnIndex = 0;
    for (int i = 0; i < kMaxPickups; ++i) {
        s_pickupOn[i] = false;
        s_pickupX[i] = 0.0f;
        s_pickupType[i] = 0;
    }
}

static void finishRun(bool crashed) {
    s_over = true;
    s_started = false;
    s_crash = crashed;
    int score = currentScore();
    if (score > s_best) {
        s_best = score;
    }
}

static float normalizedAngle(float a) {
    while (a > 3.14159265f) {
        a -= 6.2831853f;
    }
    while (a < -3.14159265f) {
        a += 6.2831853f;
    }
    return a;
}

static void updateGame(float dt, bool gas, bool brake) {
    if (!s_started || s_over) {
        return;
    }
    if (gas && s_fuel > 0.0f) {
        s_fuel -= 3.4f * dt;
    } else {
        s_fuel -= 1.6f * dt;
    }
    if (s_fuel <= 0.0f) {
        s_fuel = 0.0f;
        finishRun(false);
        return;
    }
    if (gas && s_fuel <= 0.0f) {
        gas = false;
    }

    if (s_grounded) {
        float slope = terrainSlope(s_x);
        float tx = 1.0f / std::sqrt(1.0f + slope * slope);
        float ty = -slope * tx;
        s_vt = s_vx * tx + s_vy * ty;
        s_vt += kGravity * ty * dt;
        if (gas) {
            s_vt += kEngine * dt;
        }
        if (brake) {
            s_vt -= kBrake * dt;
        }
        s_vt -= s_vt * 0.22f * dt;
        if (!gas && !brake) {
            if (s_vt > 0.0f) {
                s_vt -= 26.0f * dt;
                if (s_vt < 0.0f) {
                    s_vt = 0.0f;
                }
            } else if (s_vt < 0.0f) {
                s_vt += 26.0f * dt;
                if (s_vt > 0.0f) {
                    s_vt = 0.0f;
                }
            }
        }
        if (s_vt > kMaxFwd) {
            s_vt = kMaxFwd;
        }
        if (s_vt < -kMaxRev) {
            s_vt = -kMaxRev;
        }
        s_vx = s_vt * tx;
        s_vy = s_vt * ty;
        float newX = s_x + s_vx * dt;
        float freeY = s_y + s_vy * dt + 0.5f * kGravity * dt * dt;
        float gY = groundY(newX);
        if (gY > freeY + 0.01f && std::fabs(s_vt) > 55.0f) {
            s_x = newX;
            s_y = freeY;
            s_vy += kGravity * dt;
            s_grounded = false;
            s_angVel = 0.0f;
            s_airTime = 0.0f;
        } else {
            s_x = newX;
            s_y = gY;
            s_vy = s_vt * ty;
            float target = -std::atan(terrainSlope(s_x));
            s_angle += (target - s_angle) * (dt * 12.0f > 1.0f ? 1.0f : dt * 12.0f);
            s_airTime = 0.0f;
        }
    } else {
        s_vy += kGravity * dt;
        s_vx -= s_vx * 0.04f * dt;
        if (gas) {
            s_angVel -= 4.2f * dt;
        }
        if (brake) {
            s_angVel += 4.2f * dt;
        }
        if (s_angVel > 3.4f) {
            s_angVel = 3.4f;
        }
        if (s_angVel < -3.4f) {
            s_angVel = -3.4f;
        }
        s_angVel -= s_angVel * 0.50f * dt;
        s_angle += s_angVel * dt;
        s_x += s_vx * dt;
        s_y += s_vy * dt;
        s_airTime += dt;
        s_airBonus += dt * 10.0f;
        float ca2 = std::cos(s_angle);
        float sa2 = std::sin(s_angle);
        float headX = s_x + 12.0f * ca2 + 64.0f * sa2;
        float headY = s_y + 12.0f * sa2 - 64.0f * ca2;
        if (headY >= groundY(headX) - 2.0f) {
            s_y = groundY(s_x);
            finishRun(true);
            return;
        }
        float gY = groundY(s_x);
        if (s_y >= gY) {
            float landAngle = normalizedAngle(s_angle);
            if (landAngle > 1.15f || landAngle < -1.15f) {
                s_y = gY;
                finishRun(true);
                return;
            }
            float slope = terrainSlope(s_x);
            float tx = 1.0f / std::sqrt(1.0f + slope * slope);
            float ty = -slope * tx;
            float vt = s_vx * tx + s_vy * ty;
            vt *= 0.93f;
            if (vt > kMaxFwd) {
                vt = kMaxFwd;
            }
            if (vt < -kMaxRev) {
                vt = -kMaxRev;
            }
            s_vt = vt;
            s_vx = vt * tx;
            s_vy = vt * ty;
            s_y = gY;
            s_grounded = true;
            s_angVel = 0.0f;
        }
    }
    s_wheelSpin += s_vx * dt / 15.0f;

    while (s_nextSpawnX < s_x + 920.0f) {
        int slot = -1;
        for (int i = 0; i < kMaxPickups; ++i) {
            if (!s_pickupOn[i]) {
                slot = i;
                break;
            }
        }
        if (slot < 0) {
            break;
        }
        s_pickupOn[slot] = true;
        s_pickupX[slot] = s_nextSpawnX;
        s_pickupType[slot] = (s_spawnIndex % 10 == 9) ? 1 : 0;
        ++s_spawnIndex;
        s_nextSpawnX += 150.0f + static_cast<float>(nextRand() % 150u);
    }

    for (int i = 0; i < kMaxPickups; ++i) {
        if (!s_pickupOn[i]) {
            continue;
        }
        float dx = s_pickupX[i] - s_x;
        if (dx < -320.0f) {
            s_pickupOn[i] = false;
            continue;
        }
        if (std::fabs(dx) < 28.0f && std::fabs(s_y - groundY(s_pickupX[i])) < 60.0f) {
            s_pickupOn[i] = false;
            if (s_pickupType[i] == 0) {
                ++s_coins;
            } else {
                s_fuel += 26.0f;
                if (s_fuel > 100.0f) {
                    s_fuel = 100.0f;
                }
            }
        }
    }

    int score = currentScore();
    if (score > s_best) {
        s_best = score;
    }
}

static bool holdButton(const char *id, const char *label, ImVec2 size, ImU32 base, ImU32 active) {
    ImGui::InvisibleButton(id, size);
    bool held = ImGui::IsItemActive();
    bool hovered = ImGui::IsItemHovered();
    ImVec2 a = ImGui::GetItemRectMin();
    ImVec2 b = ImGui::GetItemRectMax();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    ImU32 col = held ? active : base;
    if (!held && hovered) {
        int r = static_cast<int>(((base >> IM_COL32_R_SHIFT) & 0xff) * 1.16f);
        int g = static_cast<int>(((base >> IM_COL32_G_SHIFT) & 0xff) * 1.16f);
        int bl = static_cast<int>(((base >> IM_COL32_B_SHIFT) & 0xff) * 1.16f);
        col = IM_COL32(r, g, bl, 255);
    }
    draw->AddRectFilled(a, b, col, 14.0f);
    draw->AddRect(a, b, IM_COL32(255, 255, 255, 95), 14.0f, 0, 2.0f);
    ImVec2 ts = ImGui::CalcTextSize(label);
    draw->AddText(ImVec2((a.x + b.x - ts.x) * 0.5f, (a.y + b.y - ts.y) * 0.5f), IM_COL32(255, 255, 255, 255), label);
    return held;
}

static ImVec2 toScreen(float wx, float wy, float baseX, float vehScreenX, float yBase, float worldX) {
    return ImVec2(baseX + vehScreenX + (wx - worldX), yBase + wy);
}

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(60, 80), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(460, 530), ImGuiCond_FirstUseEver);
    ImGui::Begin("Hill Climb");

    float avail = ImGui::GetContentRegionAvail().x;
    if (avail < 240.0f) {
        avail = 240.0f;
    }
    const float canvasH = 310.0f;
    ImGui::InvisibleButton("##hill_climb_canvas", ImVec2(avail, canvasH));
    ImVec2 p0 = ImGui::GetItemRectMin();
    ImVec2 p1(p0.x + avail, p0.y + canvasH);

    bool gasHeld = false;
    bool brakeHeld = false;
    {
        float startX = ImGui::GetCursorStartPos().x;
        float contentW = ImGui::GetContentRegionAvail().x;
        float gap = 10.0f;
        float gasW = 160.0f;
        float brakeW = 128.0f;
        float padW = gasW + brakeW + gap;
        float padX = startX + (contentW - padW) * 0.5f;
        if (padX < startX) {
            padX = startX;
        }
        ImGui::SetCursorPosX(padX);
        gasHeld = holdButton("##gas", "GAS", ImVec2(gasW, 58.0f), IM_COL32(38, 148, 80, 255), IM_COL32(62, 205, 112, 255));
        ImGui::SameLine(0.0f, gap);
        brakeHeld = holdButton("##brake", "BRAKE", ImVec2(brakeW, 58.0f), IM_COL32(168, 60, 56, 255), IM_COL32(228, 90, 82, 255));
    }

    bool gasDown = gasHeld || ImGui::IsKeyDown(ImGuiKey_RightArrow) || ImGui::IsKeyDown(ImGuiKey_D) || ImGui::IsKeyDown(ImGuiKey_Space) || ImGui::IsKeyDown(ImGuiKey_UpArrow);
    bool brakeDown = brakeHeld || ImGui::IsKeyDown(ImGuiKey_LeftArrow) || ImGui::IsKeyDown(ImGuiKey_A) || ImGui::IsKeyDown(ImGuiKey_DownArrow);

    if (!s_started && !s_over && (gasDown || brakeDown)) {
        resetGame();
    }

    if (ImGui::Button(s_over ? "Restart" : (s_started ? "Restart" : "Start"), ImVec2(112.0f, 38.0f))) {
        resetGame();
    }
    ImGui::SameLine();
    if (ImGui::Button("Exit", ImVec2(88.0f, 38.0f))) {
        ani::requestExit();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("Hold GAS to climb, BRAKE to slow");

    float dt = ImGui::GetIO().DeltaTime;
    if (dt < 0.0f) {
        dt = 0.0f;
    }
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    updateGame(dt, gasDown, brakeDown);

    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddRectFilledMultiColor(p0, p1,
        IM_COL32(26, 52, 96, 255), IM_COL32(86, 132, 176, 255),
        IM_COL32(146, 188, 208, 255), IM_COL32(56, 92, 132, 255));
    draw->AddCircleFilled(ImVec2(p0.x + avail * 0.80f, p0.y + 58.0f), 10.0f, IM_COL32(255, 210, 126, 235), 20);

    for (int i = 0; i < 4; ++i) {
        float span = avail + 200.0f;
        float raw = std::fmod(s_x * 0.10f + static_cast<float>(i) * 173.0f + 140.0f, span);
        if (raw < 0.0f) {
            raw += span;
        }
        float cloudX = raw - 100.0f;
        float cloudY = p0.y + 40.0f + static_cast<float>((i * 37) % 48);
        ImU32 cloudCol = IM_COL32(232, 242, 252, 40);
        draw->AddCircleFilled(ImVec2(p0.x + cloudX, cloudY), 16.0f, cloudCol, 20);
        draw->AddCircleFilled(ImVec2(p0.x + cloudX + 20.0f, cloudY + 4.0f), 21.0f, cloudCol, 20);
        draw->AddCircleFilled(ImVec2(p0.x + cloudX + 42.0f, cloudY + 5.0f), 14.0f, cloudCol, 20);
    }

    const float yBase = p0.y + canvasH - 78.0f;
    const float vehScreenX = avail * 0.30f;
    const int samples = 52;
    const float step = avail / static_cast<float>(samples);

    for (int layer = 0; layer < 2; ++layer) {
        float camFactor = (layer == 0) ? 0.16f : 0.32f;
        float base = (layer == 0) ? p0.y + canvasH - 108.0f : p0.y + canvasH - 84.0f;
        float amp = (layer == 0) ? 24.0f : 30.0f;
        float freq = (layer == 0) ? 0.0040f : 0.0064f;
        ImU32 col = (layer == 0) ? IM_COL32(58, 96, 126, 255) : IM_COL32(42, 76, 102, 255);
        float prevX = p0.x;
        float prevY = base - amp * std::sin((s_x * camFactor) * freq);
        for (int i = 1; i <= samples; ++i) {
            float sx = p0.x + static_cast<float>(i) * step;
            float w = s_x * camFactor + static_cast<float>(i) * step;
            float sy = base - amp * std::sin(w * freq) - amp * 0.35f * std::sin(w * freq * 2.3f + 1.0f);
            draw->AddQuadFilled(ImVec2(prevX, prevY), ImVec2(sx, sy), ImVec2(sx, p1.y), ImVec2(prevX, p1.y), col);
            prevX = sx;
            prevY = sy;
        }
    }

    ImVec2 terrainPts[64];
    int terrainCount = 0;
    float prevX = p0.x;
    float prevY = yBase - terrainHeight(s_x + (p0.x - vehScreenX - p0.x));
    terrainPts[terrainCount++] = ImVec2(prevX, prevY);
    for (int i = 1; i <= samples; ++i) {
        float lx = static_cast<float>(i) * step;
        float wx = s_x + (lx - vehScreenX);
        float sx = p0.x + lx;
        float sy = yBase - terrainHeight(wx);
        draw->AddQuadFilled(ImVec2(prevX, prevY), ImVec2(sx, sy), ImVec2(sx, p1.y), ImVec2(prevX, p1.y), IM_COL32(72, 52, 40, 255));
        prevX = sx;
        prevY = sy;
        if (terrainCount < 64) {
            terrainPts[terrainCount++] = ImVec2(sx, sy);
        }
    }
    draw->AddPolyline(terrainPts, terrainCount, IM_COL32(82, 186, 98, 255), 0, 6.0f);

    for (int i = 0; i < kMaxPickups; ++i) {
        if (!s_pickupOn[i]) {
            continue;
        }
        ImVec2 sp = toScreen(s_pickupX[i], groundY(s_pickupX[i]) - 24.0f, p0.x, vehScreenX, yBase, s_x);
        if (sp.x < p0.x - 24.0f || sp.x > p1.x + 24.0f) {
            continue;
        }
        if (s_pickupType[i] == 0) {
            draw->AddCircleFilled(sp, 9.0f, IM_COL32(255, 208, 70, 255), 18);
            draw->AddCircle(sp, 6.0f, IM_COL32(180, 120, 20, 255), 18, 2.0f);
        } else {
            draw->AddRectFilled(ImVec2(sp.x - 8.0f, sp.y - 10.0f), ImVec2(sp.x + 8.0f, sp.y + 12.0f), IM_COL32(232, 82, 64, 255), 3.0f);
            draw->AddRectFilled(ImVec2(sp.x - 4.0f, sp.y - 15.0f), ImVec2(sp.x + 4.0f, sp.y - 9.0f), IM_COL32(255, 170, 80, 255), 2.0f);
            draw->AddLine(ImVec2(sp.x - 4.0f, sp.y - 2.0f), ImVec2(sp.x + 4.0f, sp.y - 2.0f), IM_COL32(255, 235, 210, 230), 2.0f);
            draw->AddLine(ImVec2(sp.x - 4.0f, sp.y + 4.0f), ImVec2(sp.x + 4.0f, sp.y + 4.0f), IM_COL32(255, 235, 210, 150), 2.0f);
        }
    }

    ImVec2 contact = toScreen(s_x, s_y, p0.x, vehScreenX, yBase, s_x);
    float ca = std::cos(s_angle);
    float sa = std::sin(s_angle);
    auto localToScreen = [contact, ca, sa](float lx, float ly) {
        return ImVec2(contact.x + lx * ca - ly * sa, contact.y + lx * sa + ly * ca);
    };

    ImVec2 rearWheel = localToScreen(-27.0f, -15.0f);
    ImVec2 frontWheel = localToScreen(27.0f, -15.0f);
    float wheelR = 15.0f;
    draw->AddCircleFilled(rearWheel, wheelR, IM_COL32(20, 22, 26, 255), 22);
    draw->AddCircleFilled(frontWheel, wheelR, IM_COL32(20, 22, 26, 255), 22);
    draw->AddCircle(rearWheel, wheelR, IM_COL32(220, 228, 236, 255), 22, 2.0f);
    draw->AddCircle(frontWheel, wheelR, IM_COL32(220, 228, 236, 255), 22, 2.0f);
    draw->AddCircleFilled(rearWheel, 8.0f, IM_COL32(150, 160, 172, 255), 16);
    draw->AddCircleFilled(frontWheel, 8.0f, IM_COL32(150, 160, 172, 255), 16);
    for (int k = 0; k < 3; ++k) {
        float wa = s_wheelSpin + static_cast<float>(k) * 1.047f;
        float dx = std::cos(wa) * 7.0f;
        float dy = std::sin(wa) * 7.0f;
        draw->AddLine(ImVec2(rearWheel.x - dx, rearWheel.y - dy), ImVec2(rearWheel.x + dx, rearWheel.y + dy), IM_COL32(60, 68, 78, 255), 2.0f);
        draw->AddLine(ImVec2(frontWheel.x - dx, frontWheel.y - dy), ImVec2(frontWheel.x + dx, frontWheel.y + dy), IM_COL32(60, 68, 78, 255), 2.0f);
    }

    ImVec2 body[8] = {
        localToScreen(-38.0f, -20.0f),
        localToScreen(-34.0f, -40.0f),
        localToScreen(-10.0f, -44.0f),
        localToScreen(2.0f, -58.0f),
        localToScreen(22.0f, -58.0f),
        localToScreen(30.0f, -43.0f),
        localToScreen(38.0f, -40.0f),
        localToScreen(38.0f, -20.0f)
    };
    draw->AddConvexPolyFilled(body, 8, IM_COL32(236, 122, 52, 255));
    draw->AddPolyline(body, 8, IM_COL32(120, 56, 22, 255), ImDrawFlags_Closed, 2.5f);

    ImVec2 stripe[4] = {
        localToScreen(-32.0f, -32.0f),
        localToScreen(34.0f, -32.0f),
        localToScreen(34.0f, -27.0f),
        localToScreen(-32.0f, -27.0f)
    };
    draw->AddConvexPolyFilled(stripe, 4, IM_COL32(40, 48, 62, 255));

    ImVec2 window[4] = {
        localToScreen(4.0f, -56.0f),
        localToScreen(21.0f, -56.0f),
        localToScreen(28.0f, -43.0f),
        localToScreen(4.0f, -43.0f)
    };
    draw->AddConvexPolyFilled(window, 4, IM_COL32(146, 208, 240, 255));

    ImVec2 roofLight = localToScreen(12.0f, -62.0f);
    draw->AddCircleFilled(roofLight, 4.0f, IM_COL32(255, 228, 120, 255), 12);

    if (s_airTime > 0.35f) {
        draw->AddText(ImVec2(contact.x - 6.0f, contact.y - 96.0f), IM_COL32(255, 232, 140, 255), "AIR!");
    }

    char buf[128];
    int score = currentScore();
    std::snprintf(buf, sizeof(buf), "Score %d   Coins %d   Best %d", score, s_coins, s_best);
    draw->AddText(ImVec2(p0.x + 12.0f, p0.y + 8.0f), IM_COL32(245, 248, 252, 255), buf);
    if (s_grounded) {
        draw->AddText(ImVec2(p0.x + 12.0f, p0.y + 28.0f), IM_COL32(176, 204, 228, 220), "Hold GAS to climb, BRAKE to slow");
    } else {
        draw->AddText(ImVec2(p0.x + 12.0f, p0.y + 28.0f), IM_COL32(255, 232, 150, 240), "Airborne - release GAS to level out");
    }

    float barW = 126.0f;
    float barH = 14.0f;
    float barX = p0.x + avail - barW - 12.0f;
    float barY = p0.y + 12.0f;
    draw->AddRectFilled(ImVec2(barX - 2.0f, barY - 2.0f), ImVec2(barX + barW + 2.0f, barY + barH + 2.0f), IM_COL32(12, 18, 28, 190), 6.0f);
    float fillW = barW * (s_fuel / 100.0f);
    ImU32 fuelCol = IM_COL32(84, 210, 118, 255);
    if (s_fuel < 25.0f) {
        fuelCol = IM_COL32(240, 82, 82, 255);
    } else if (s_fuel < 55.0f) {
        fuelCol = IM_COL32(245, 196, 82, 255);
    }
    if (fillW > 0.0f) {
        draw->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + fillW, barY + barH), fuelCol, 4.0f);
    }
    std::snprintf(buf, sizeof(buf), "FUEL %d%%", static_cast<int>(s_fuel + 0.5f));
    draw->AddText(ImVec2(barX + barW - 96.0f, barY + 20.0f), IM_COL32(220, 235, 245, 230), buf);

    if (!s_started && !s_over) {
        draw->AddText(ImGui::GetFont(), 22.0f, ImVec2(p0.x + avail * 0.5f - 122.0f, p0.y + 128.0f), IM_COL32(245, 248, 252, 255), "Hold GAS to start");
        draw->AddText(ImGui::GetFont(), 16.0f, ImVec2(p0.x + avail * 0.5f - 124.0f, p0.y + 160.0f), IM_COL32(208, 226, 242, 230), "Hit ramps fast, land on your wheels");
    }
    if (s_over) {
        if (s_crash) {
            std::snprintf(buf, sizeof(buf), "Crashed! Score %d", score);
            draw->AddText(ImGui::GetFont(), 21.0f, ImVec2(p0.x + avail * 0.5f - 112.0f, p0.y + 128.0f), IM_COL32(255, 110, 110, 255), buf);
            draw->AddText(ImGui::GetFont(), 16.0f, ImVec2(p0.x + avail * 0.5f - 132.0f, p0.y + 160.0f), IM_COL32(225, 235, 245, 230), "Flipped over - release GAS in air");
        } else {
            std::snprintf(buf, sizeof(buf), "Out of fuel - score %d", score);
            draw->AddText(ImGui::GetFont(), 21.0f, ImVec2(p0.x + avail * 0.5f - 128.0f, p0.y + 128.0f), IM_COL32(255, 126, 126, 255), buf);
            draw->AddText(ImGui::GetFont(), 16.0f, ImVec2(p0.x + avail * 0.5f - 112.0f, p0.y + 160.0f), IM_COL32(225, 235, 245, 230), "Collect fuel cans to go further");
        }
    }

    ImGui::End();
}
