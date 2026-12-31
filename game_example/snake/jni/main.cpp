/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdio>

#include "ani/ui.h"

static const int kGrid = 18;
static const int kMaxCells = kGrid * kGrid;
static const int kDirX[4] = {1, -1, 0, 0};
static const int kDirY[4] = {0, 0, 1, -1};

static int s_snakeX[kMaxCells];
static int s_snakeY[kMaxCells];
static int s_len = 0;
static int s_dir = 0;
static int s_nextDir = 0;
static int s_foodX = 0;
static int s_foodY = 0;
static int s_score = 0;
static int s_best = 0;
static unsigned int s_rng = 0x9e3779b9u;
static float s_accum = 0.0f;
static float s_delay = 0.24f;
static bool s_started = false;
static bool s_paused = false;
static bool s_over = false;

static unsigned int nextRand() {
    s_rng = s_rng * 1664525u + 1013904223u;
    return (s_rng >> 16) & 0x7fffu;
}

static bool occupied(int x, int y) {
    for (int i = 0; i < s_len; ++i) {
        if (s_snakeX[i] == x && s_snakeY[i] == y) {
            return true;
        }
    }
    return false;
}

static void spawnFood() {
    int x = 0;
    int y = 0;
    for (int tries = 0; tries < 300; ++tries) {
        x = static_cast<int>(nextRand() % static_cast<unsigned int>(kGrid));
        y = static_cast<int>(nextRand() % static_cast<unsigned int>(kGrid));
        if (!occupied(x, y)) {
            break;
        }
    }
    s_foodX = x;
    s_foodY = y;
}

static void resetGame() {
    s_len = 4;
    for (int i = 0; i < s_len; ++i) {
        s_snakeX[i] = 6 - i;
        s_snakeY[i] = kGrid / 2;
    }
    s_dir = 0;
    s_nextDir = 0;
    s_score = 0;
    s_accum = 0.0f;
    s_delay = 0.24f;
    s_started = true;
    s_paused = false;
    s_over = false;
    spawnFood();
}

static void setDir(int dir) {
    if (s_len > 1) {
        if (kDirX[dir] == -kDirX[s_dir] && kDirY[dir] == -kDirY[s_dir]) {
            return;
        }
    }
    s_nextDir = dir;
}

static void finishGame() {
    s_over = true;
    s_paused = false;
    if (s_score > s_best) {
        s_best = s_score;
    }
}

static void tick() {
    s_dir = s_nextDir;
    int headX = s_snakeX[0] + kDirX[s_dir];
    int headY = s_snakeY[0] + kDirY[s_dir];
    if (headX < 0) {
        headX = kGrid - 1;
    }
    if (headX >= kGrid) {
        headX = 0;
    }
    if (headY < 0) {
        headY = kGrid - 1;
    }
    if (headY >= kGrid) {
        headY = 0;
    }
    bool eating = (headX == s_foodX && headY == s_foodY);
    int limit = eating ? s_len : s_len - 1;
    for (int i = 0; i < limit; ++i) {
        if (s_snakeX[i] == headX && s_snakeY[i] == headY) {
            finishGame();
            return;
        }
    }
    if (eating) {
        if (s_len < kMaxCells) {
            ++s_len;
        }
        ++s_score;
        if (s_delay > 0.11f) {
            s_delay -= 0.002f;
        }
    }
    for (int i = s_len - 1; i > 0; --i) {
        s_snakeX[i] = s_snakeX[i - 1];
        s_snakeY[i] = s_snakeY[i - 1];
    }
    s_snakeX[0] = headX;
    s_snakeY[0] = headY;
    if (eating) {
        spawnFood();
    }
}

static void updateGame(float dt) {
    if (!s_started || s_paused || s_over) {
        return;
    }
    s_accum += dt;
    int guard = 0;
    while (s_accum >= s_delay && guard < 8) {
        s_accum -= s_delay;
        tick();
        if (s_over) {
            break;
        }
        ++guard;
    }
    if (guard >= 8 && s_accum > s_delay) {
        s_accum = 0.0f;
    }
}

static bool arrowButton(const char *id, int dir, ImVec2 size) {
    bool clicked = ImGui::InvisibleButton(id, size);
    bool hovered = ImGui::IsItemHovered();
    bool active = ImGui::IsItemActive();
    ImVec2 a = ImGui::GetItemRectMin();
    ImVec2 b = ImGui::GetItemRectMax();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    ImU32 bg = IM_COL32(26, 38, 52, 255);
    if (active) {
        bg = IM_COL32(50, 120, 90, 255);
    } else if (hovered) {
        bg = IM_COL32(40, 90, 75, 255);
    }
    draw->AddRectFilled(a, b, bg, 12.0f);
    draw->AddRect(a, b, IM_COL32(90, 130, 150, 210), 12.0f, 0, 2.0f);
    ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    float s = size.x < size.y ? size.x : size.y;
    s *= 0.24f;
    ImU32 arrowCol = IM_COL32(190, 240, 220, 255);
    if (dir == 0) {
        draw->AddTriangleFilled(ImVec2(c.x + s, c.y), ImVec2(c.x - s * 0.6f, c.y - s), ImVec2(c.x - s * 0.6f, c.y + s), arrowCol);
    } else if (dir == 1) {
        draw->AddTriangleFilled(ImVec2(c.x - s, c.y), ImVec2(c.x + s * 0.6f, c.y - s), ImVec2(c.x + s * 0.6f, c.y + s), arrowCol);
    } else if (dir == 2) {
        draw->AddTriangleFilled(ImVec2(c.x, c.y + s), ImVec2(c.x - s, c.y - s * 0.6f), ImVec2(c.x + s, c.y - s * 0.6f), arrowCol);
    } else {
        draw->AddTriangleFilled(ImVec2(c.x, c.y - s), ImVec2(c.x - s, c.y + s * 0.6f), ImVec2(c.x + s, c.y + s * 0.6f), arrowCol);
    }
    return clicked;
}

static ImU32 snakeColor(int index, int len) {
    float t = (len > 1) ? static_cast<float>(index) / static_cast<float>(len - 1) : 0.0f;
    int r = static_cast<int>(120.0f + (28.0f - 120.0f) * t);
    int g = static_cast<int>(248.0f + (150.0f - 248.0f) * t);
    int b = static_cast<int>(160.0f + (98.0f - 160.0f) * t);
    return IM_COL32(r, g, b, 255);
}

void ui_main() {
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_W)) {
        setDir(3);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_S)) {
        setDir(2);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_A)) {
        setDir(1);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_D)) {
        setDir(0);
    }

    float dt = ImGui::GetIO().DeltaTime;
    if (dt < 0.0f) {
        dt = 0.0f;
    }
    if (dt > 0.05f) {
        dt = 0.05f;
    }
    updateGame(dt);

    ImGui::SetNextWindowPos(ImVec2(60, 60), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(460, 680), ImGuiCond_FirstUseEver);
    ImGui::Begin("Snake");

    float contentW = ImGui::GetContentRegionAvail().x;
    float board = contentW;
    if (board > 396.0f) {
        board = 396.0f;
    }
    if (board < 180.0f) {
        board = 180.0f;
    }
    float cell = board / static_cast<float>(kGrid);
    float startX = ImGui::GetCursorStartPos().x;
    float boardX = startX + (contentW - board) * 0.5f;
    if (boardX < startX) {
        boardX = startX;
    }
    ImGui::SetCursorPosX(boardX);
    ImGui::InvisibleButton("##snake_board", ImVec2(board, board));
    ImVec2 p0 = ImGui::GetItemRectMin();
    ImVec2 p1(p0.x + board, p0.y + board);
    ImDrawList *draw = ImGui::GetWindowDrawList();

    draw->AddRectFilled(p0, p1, IM_COL32(12, 18, 28, 255), 10.0f);
    for (int y = 0; y < kGrid; ++y) {
        for (int x = 0; x < kGrid; ++x) {
            if (((x + y) & 1) == 0) {
                ImVec2 a(p0.x + static_cast<float>(x) * cell, p0.y + static_cast<float>(y) * cell);
                ImVec2 b(a.x + cell, a.y + cell);
                draw->AddRectFilled(a, b, IM_COL32(255, 255, 255, 7));
            }
        }
    }
    for (int i = 1; i < kGrid; ++i) {
        float off = cell * static_cast<float>(i);
        draw->AddLine(ImVec2(p0.x + off, p0.y), ImVec2(p0.x + off, p1.y), IM_COL32(140, 190, 220, 14));
        draw->AddLine(ImVec2(p0.x, p0.y + off), ImVec2(p1.x, p0.y + off), IM_COL32(140, 190, 220, 14));
    }
    draw->AddRect(p0, p1, IM_COL32(85, 130, 160, 180), 10.0f, 0, 2.0f);

    float foodCx = p0.x + (static_cast<float>(s_foodX) + 0.5f) * cell;
    float foodCy = p0.y + (static_cast<float>(s_foodY) + 0.5f) * cell;
    float foodR = cell * 0.30f;
    draw->AddCircleFilled(ImVec2(foodCx, foodCy), foodR, IM_COL32(238, 72, 82, 255), 20);
    draw->AddCircleFilled(ImVec2(foodCx - foodR * 0.32f, foodCy - foodR * 0.32f), foodR * 0.28f, IM_COL32(255, 190, 190, 200), 12);
    draw->AddLine(ImVec2(foodCx, foodCy - foodR), ImVec2(foodCx + foodR * 0.18f, foodCy - foodR * 1.45f), IM_COL32(160, 110, 60, 255), 2.0f);
    draw->AddTriangleFilled(ImVec2(foodCx + foodR * 0.15f, foodCy - foodR * 1.25f), ImVec2(foodCx + foodR * 1.15f, foodCy - foodR * 1.65f), ImVec2(foodCx + foodR * 0.95f, foodCy - foodR * 0.85f), IM_COL32(82, 210, 120, 255));

    for (int i = s_len - 1; i >= 0; --i) {
        float x0 = p0.x + static_cast<float>(s_snakeX[i]) * cell + 1.5f;
        float y0 = p0.y + static_cast<float>(s_snakeY[i]) * cell + 1.5f;
        float x1 = x0 + cell - 3.0f;
        float y1 = y0 + cell - 3.0f;
        draw->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), snakeColor(i, s_len), cell * 0.26f);
        if (i == 0) {
            draw->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(220, 255, 230, 220), cell * 0.26f, 0, 1.5f);
            float cx = (x0 + x1) * 0.5f;
            float cy = (y0 + y1) * 0.5f;
            float df = cell * 0.17f;
            float ds = cell * 0.19f;
            float ex = kDirX[s_dir] * df;
            float ey = kDirY[s_dir] * df;
            float px = kDirX[s_dir] == 0 ? 0.0f : 1.0f;
            float py = kDirY[s_dir] == 0 ? 0.0f : 1.0f;
            float e1x = cx + ex - ds * py;
            float e1y = cy + ey - ds * px;
            float e2x = cx + ex + ds * py;
            float e2y = cy + ey + ds * px;
            draw->AddCircleFilled(ImVec2(e1x, e1y), cell * 0.13f, IM_COL32(250, 255, 250, 255), 12);
            draw->AddCircleFilled(ImVec2(e2x, e2y), cell * 0.13f, IM_COL32(250, 255, 250, 255), 12);
            draw->AddCircleFilled(ImVec2(e1x + kDirX[s_dir] * cell * 0.045f, e1y + kDirY[s_dir] * cell * 0.045f), cell * 0.065f, IM_COL32(16, 24, 28, 255), 10);
            draw->AddCircleFilled(ImVec2(e2x + kDirX[s_dir] * cell * 0.045f, e2y + kDirY[s_dir] * cell * 0.045f), cell * 0.065f, IM_COL32(16, 24, 28, 255), 10);
        }
    }

    if (!s_started && !s_over) {
        draw->AddText(ImGui::GetFont(), 22.0f, ImVec2(p0.x + 34.0f, p0.y + board * 0.5f - 14.0f), IM_COL32(235, 244, 250, 255), "Press Start to play");
    }
    if (s_over) {
        char msg[64];
        std::snprintf(msg, sizeof(msg), "Game over - score %d", s_score);
        draw->AddText(ImGui::GetFont(), 22.0f, ImVec2(p0.x + 34.0f, p0.y + board * 0.5f - 14.0f), IM_COL32(255, 130, 130, 255), msg);
    }
    if (s_paused && !s_over) {
        draw->AddText(ImGui::GetFont(), 22.0f, ImVec2(p0.x + 34.0f, p0.y + board * 0.5f - 14.0f), IM_COL32(255, 220, 120, 255), "Paused");
    }

    const char *state = "Ready";
    if (s_over) {
        state = "Game over";
    } else if (s_paused) {
        state = "Paused";
    } else if (s_started) {
        state = "Running";
    }
    ImGui::Text("Score %d", s_score);
    ImGui::SameLine();
    ImGui::TextDisabled("Best %d   |   %s", s_best, state);

    if (ImGui::Button(s_over ? "Restart" : (s_started ? "Restart" : "Start"), ImVec2(104.0f, 40.0f))) {
        resetGame();
    }
    ImGui::SameLine();
    if (ImGui::Button(s_paused ? "Resume" : "Pause", ImVec2(104.0f, 40.0f))) {
        if (s_started && !s_over) {
            s_paused = !s_paused;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Exit", ImVec2(88.0f, 40.0f))) {
        ani::requestExit();
    }

    float btnW = 92.0f;
    float btnH = 56.0f;
    float gap = 10.0f;
    float padW = 3.0f * btnW + 2.0f * gap;
    float padX = startX + (contentW - padW) * 0.5f;
    if (padX < startX) {
        padX = startX;
    }
    ImGui::SetCursorPosX(padX + btnW + gap);
    if (arrowButton("##snake_up", 3, ImVec2(btnW, btnH))) {
        setDir(3);
    }
    ImGui::SetCursorPosX(padX);
    if (arrowButton("##snake_left", 1, ImVec2(btnW, btnH))) {
        setDir(1);
    }
    ImGui::SameLine(0.0f, gap);
    if (arrowButton("##snake_down", 2, ImVec2(btnW, btnH))) {
        setDir(2);
    }
    ImGui::SameLine(0.0f, gap);
    if (arrowButton("##snake_right", 0, ImVec2(btnW, btnH))) {
        setDir(0);
    }
    ImGui::TextDisabled("Arrow keys / WASD or tap the big arrow buttons. Walls wrap around.");

    ImGui::End();
}
