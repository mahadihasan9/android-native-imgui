/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include <EGL/egl.h>
#include <android/native_window.h>

#include "imgui.h"
#include "imgui_internal.h"
#include "ani/keyboard.h"

namespace ani {

struct DisplayInfo {
    int width = 0;
    int height = 0;
    int rotation = 0;
    bool valid = false;
};

struct HitRect {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
};

struct QueuedInput {
    enum Kind {
        MousePos,
        MouseButton,
        MouseWheel,
        Key,
        Char,
        Tap
    };

    Kind kind = MousePos;
    float x = 0.0f;
    float y = 0.0f;
    int button = 0;
    bool down = false;
    int key = 0;
    unsigned int codepoint = 0;
};

extern DisplayInfo g_display;
extern ANativeWindow *g_window;
extern std::atomic<bool> g_running;
extern std::atomic<bool> g_block_ss;
extern std::atomic<bool> g_force_recreate;
extern std::atomic<bool> g_touch_through;

void initInput();
void shutdownInput();
void drainInput(ImGuiIO &io);
void updateHitRects();
bool isPointOnMenu(float x, float y);
bool isPointOnKeyboard(float x, float y);

void logMessage(const char *format, ...) __attribute__((format(printf, 1, 2)));
void setDebugLogging(bool enable);
bool debugLogging();

namespace embedded {
struct Image {
    const char *path;
    const unsigned char *data;
    size_t size;
};
const Image *findImage(const char *path);
const Image *imageList(size_t &count);

struct Video {
    const char *path;
    const unsigned char *data;
    size_t size;
};
const Video *findVideo(const char *path);
const Video *videoList(size_t &count);

struct Audio {
    const char *path;
    const unsigned char *data;
    size_t size;
};
const Audio *findAudio(const char *path);
const Audio *audioList(size_t &count);

struct Font {
    const char *name;
    const char *filename;
    const unsigned char *data;
    size_t size;
    int face;
};
const Font *fontList(size_t &count);
}

void resetImages();
#ifdef ANI_FEATURE_IMAGES
void drawImageWindows();
#endif

void resetVideos();
#ifdef ANI_FEATURE_VIDEO
void drawVideoWindows();
#endif

void resetAudios();
#ifdef ANI_FEATURE_AUDIO
void drawAudioWindows();
#endif

std::string executableDir();
std::string configFilePath();

bool initRenderer(ANativeWindow *window, int width, int height);
void shutdownRenderer();
void presentFrame();

void initFonts();
namespace font {
void resetFontCache();
}
void applyTheme();

void requestSurfaceRecreate();

}
