/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/internal.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>

#include <android/log.h>
#include <android/native_window.h>

#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include "ANativeWindowCreator.h"
#include "ani/ani.h"
#include "imgui_impl_opengl3.h"

#define ANI_LOG(...) __android_log_print(ANDROID_LOG_INFO, "android-native-imgui", __VA_ARGS__)

#ifndef EGL_OPENGL_ES3_BIT
#define EGL_OPENGL_ES3_BIT 0x00000040
#endif

namespace ani {

DisplayInfo g_display{};
ANativeWindow *g_window = nullptr;
std::atomic<bool> g_running{true};
std::atomic<bool> g_block_ss{false};
std::atomic<bool> g_force_recreate{false};
std::atomic<bool> g_touch_through{false};

static EGLDisplay s_egl_display = EGL_NO_DISPLAY;
static EGLSurface s_egl_surface = EGL_NO_SURFACE;
static EGLContext s_egl_context = EGL_NO_CONTEXT;
static bool s_imgui_ready = false;

static bool createEglContext() {
    const EGLint config_attributes[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 16,
        EGL_NONE
    };

    s_egl_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (s_egl_display == EGL_NO_DISPLAY || eglInitialize(s_egl_display, nullptr, nullptr) != EGL_TRUE) {
        ANI_LOG("eglInitialize failed");
        return false;
    }

    EGLint config_count = 0;
    EGLConfig config = nullptr;
    if (eglChooseConfig(s_egl_display, config_attributes, &config, 1, &config_count) != EGL_TRUE ||
        config_count < 1) {
        ANI_LOG("eglChooseConfig failed");
        return false;
    }

    EGLint native_format = 0;
    eglGetConfigAttrib(s_egl_display, config, EGL_NATIVE_VISUAL_ID, &native_format);
    ANativeWindow_setBuffersGeometry(g_window, g_display.width, g_display.height, native_format);

    const EGLint context_attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    s_egl_context = eglCreateContext(s_egl_display, config, EGL_NO_CONTEXT, context_attributes);
    s_egl_surface = eglCreateWindowSurface(s_egl_display, config, g_window, nullptr);

    if (s_egl_context == EGL_NO_CONTEXT || s_egl_surface == EGL_NO_SURFACE) {
        ANI_LOG("eglCreateContext/eglCreateWindowSurface failed");
        return false;
    }

    if (eglMakeCurrent(s_egl_display, s_egl_surface, s_egl_surface, s_egl_context) != EGL_TRUE) {
        ANI_LOG("eglMakeCurrent failed");
        return false;
    }

    eglSwapInterval(s_egl_display, 0);
    glViewport(0, 0, g_display.width, g_display.height);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    return true;
}

static void destroyEglContext() {
    if (s_egl_display == EGL_NO_DISPLAY) {
        return;
    }
    eglMakeCurrent(s_egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (s_egl_context != EGL_NO_CONTEXT) {
        eglDestroyContext(s_egl_display, s_egl_context);
    }
    if (s_egl_surface != EGL_NO_SURFACE) {
        eglDestroySurface(s_egl_display, s_egl_surface);
    }
    eglTerminate(s_egl_display);
    s_egl_display = EGL_NO_DISPLAY;
    s_egl_surface = EGL_NO_SURFACE;
    s_egl_context = EGL_NO_CONTEXT;
}

bool initRenderer(ANativeWindow *window, int width, int height) {
    g_window = window;
    g_display.width = width;
    g_display.height = height;

    ANativeWindow_acquire(g_window);

    if (!createEglContext()) {
        destroyEglContext();
        ANativeWindow_release(g_window);
        g_window = nullptr;
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    applyTheme();
    initFonts();

    if (!ImGui_ImplOpenGL3_Init("#version 300 es")) {
        ANI_LOG("ImGui_ImplOpenGL3_Init failed");
        ImGui::DestroyContext();
        destroyEglContext();
        ANativeWindow_release(g_window);
        g_window = nullptr;
        return false;
    }

    s_imgui_ready = true;
    return true;
}

void shutdownRenderer() {
    if (!s_imgui_ready) {
        return;
    }
    s_imgui_ready = false;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext();
    destroyEglContext();
    if (g_window) {
        ANativeWindow_release(g_window);
        g_window = nullptr;
    }
}

void presentFrame() {
    glViewport(0, 0, g_display.width, g_display.height);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    eglSwapBuffers(s_egl_display, s_egl_surface);
}

static bool openSurface() {
    g_window = android::ANativeWindowCreator::Create(
        "android-native-imgui", g_display.width, g_display.height, g_block_ss.load());
    if (!g_window) {
        ANI_LOG("surface creation failed");
        return false;
    }
    return true;
}

static void closeSurface() {
    if (g_window) {
        android::ANativeWindowCreator::Destroy(g_window);
        g_window = nullptr;
    }
    android::ANativeWindowCreator::Cleanup();
}

static void recreateSurface() {
    ANI_LOG("recreating surface (blockSS=%d)", g_block_ss.load() ? 1 : 0);
    shutdownRenderer();
    closeSurface();
    if (!openSurface()) {
        g_running = false;
        return;
    }
    if (!initRenderer(g_window, g_display.width, g_display.height)) {
        g_running = false;
        return;
    }
}

void requestSurfaceRecreate() {
    g_force_recreate = true;
}

void run() {
    android::ANativeWindowCreator::DisplayInfo info = android::ANativeWindowCreator::GetDisplayInfo();
    if (info.width <= 0 || info.height <= 0) {
        ANI_LOG("invalid display info, using fallback");
        g_display.width = 1080;
        g_display.height = 1920;
    } else {
        g_display.width = info.width;
        g_display.height = info.height;
        g_display.rotation = info.orientation;
    }
    g_display.valid = true;
    ANI_LOG("display %dx%d rotation=%d", g_display.width, g_display.height, g_display.rotation);

    if (!openSurface()) {
        return;
    }
    if (!initRenderer(g_window, g_display.width, g_display.height)) {
        closeSurface();
        return;
    }

    initInput();

    auto last = std::chrono::steady_clock::now();
    while (g_running.load()) {
        if (g_force_recreate.exchange(false)) {
            recreateSurface();
            if (!g_running.load()) {
                break;
            }
        }

        drainInput(ImGui::GetIO());
        ImGui_ImplOpenGL3_NewFrame();
        ImGui::NewFrame();

        ui_main();
        virtualKeyboard();
        ImGui::RenderNotifications();

        ImGui::Render();
        presentFrame();
        updateHitRects();

        android::ANativeWindowCreator::ProcessMirrorDisplay();

        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(now - last).count();
        if (elapsed < 16000) {
            std::this_thread::sleep_for(std::chrono::microseconds(16000 - elapsed));
        }
        last = now;
    }

    shutdownInput();
    shutdownRenderer();
    closeSurface();
    ANI_LOG("stopped");
}

void requestExit() {
    g_running = false;
}

bool touchThrough() {
    return g_touch_through.load();
}

int screenWidth() {
    return g_display.width;
}

int screenHeight() {
    return g_display.height;
}

}

void blockSS(bool enable) {
    if (ani::g_block_ss.exchange(enable) != enable) {
        ani::requestSurfaceRecreate();
    }
}

void setTouchThrough(bool enable) {
    ani::g_touch_through = enable;
}

void notify(const char *message, int type, int duration_ms) {
    int toast_type = ImGuiToastType_Info;
    switch (type) {
        case 0: toast_type = ImGuiToastType_Success; break;
        case 1: toast_type = ImGuiToastType_Warning; break;
        case 2: toast_type = ImGuiToastType_Error; break;
        default: toast_type = ImGuiToastType_Info; break;
    }
    ImGuiToast toast(toast_type, duration_ms);
    toast.set_content("%s", message ? message : "");
    ImGui::InsertNotification(toast);
}
