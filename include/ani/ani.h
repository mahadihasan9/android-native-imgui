/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_notify.h"
#include "imgui_toggle.h"

#include "KittyMemoryEx/KittyMemoryMgr.hpp"

#include "ani/net.h"
#include "ani/keyboard.h"

namespace ani {
void run();
void requestExit();
bool touchThrough();
int screenWidth();
int screenHeight();
}

void ui_main();

namespace KittyMemoryEx {
KittyMemoryMgr &mem();
MemoryPatch asmPatch(uintptr_t address, const std::string &code);
MemoryPatch hexPatch(uintptr_t address, const std::string &hex);
MemoryPatch bytesPatch(uintptr_t address, const void *data, size_t size);
bool patchWithAsm(uintptr_t address, const std::string &code);
}

void blockSS(bool enable);
void setTouchThrough(bool enable);
void debug(bool enable);
void saveConfig(const nlohmann::json &data, bool encrypted = false);
nlohmann::json loadConfig();
std::string configPath();
void notify(const char *message, int type = 0, int duration_ms = 3000);

void LOGI(const char *format, ...) __attribute__((format(printf, 1, 2)));
void LOGW(const char *format, ...) __attribute__((format(printf, 1, 2)));
void LOGE(const char *format, ...) __attribute__((format(printf, 1, 2)));
void LOGD(const char *format, ...) __attribute__((format(printf, 1, 2)));

std::string readTerminal();
bool readTerminal(std::string &line);
void writeTerminal(const std::string &text);
void writeTerminal(const char *text);

std::string readClipboard();
void writeClipboard(const std::string &text);
bool pasteClipboard(std::string &text);
bool pasteClipboard();

void showImage(const char *path, float height = 0.0f, float width = 0.0f);
