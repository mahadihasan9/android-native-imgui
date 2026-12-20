/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include "imgui.h"
#include "imgui_notify.h"
#include "imgui_toggle.h"

namespace ani {
void run();
void requestExit();
bool touchThrough();
int screenWidth();
int screenHeight();
int touchRotation();
bool swipe(float start_x, float start_y, float end_x, float end_y);
}

void ui_main();

void blockSS(bool enable);
void setTouchThrough(bool enable);
void debug(bool enable);
void notify(const char *message, int type = 0, int duration_ms = 3000);
