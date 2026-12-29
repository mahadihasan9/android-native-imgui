/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include "imgui.h"

namespace ani {
void run();
void requestExit();
bool touchThrough();
int screenWidth();
int screenHeight();
int touchRotation();
bool swipe(float start_x, float start_y, float end_x, float end_y);
bool appOpen(const char *package);
bool appClose(const char *package);
void setTargetFPS(int fps);
int targetFPS();
void setIdleFPS(int fps);
int idleFPS();
}

void ui_main();

void blockSS(bool enable);
void setTouchThrough(bool enable);
void debug(bool enable);
