/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/internal.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#include <unistd.h>

#include <android/log.h>
#include <android/native_window.h>

#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include "ANativeWindowCreator.h"
#include "ani/ui.h"
#ifdef ANI_FEATURE_NOTIFY
#include "ani/ui/notify.h"
#endif
#include "imgui_impl_opengl3.h"

#define ANI_LOG(...) ::ani::logMessage(__VA_ARGS__)

#ifndef EGL_OPENGL_ES3_BIT
#define EGL_OPENGL_ES3_BIT 0x00000040
#endif

namespace ani {

static std::atomic<bool> s_debug_log{false};

void logMessage(const char *format, ...) {
    va_list args;
    va_start(args, format);
    __android_log_vprint(ANDROID_LOG_INFO, "android-native-imgui", format, args);
    va_end(args);

    if (!s_debug_log.load()) {
        return;
    }

    va_start(args, format);
    std::fprintf(stderr, "[android-native-imgui] ");
    std::vfprintf(stderr, format, args);
    std::fputc('\n', stderr);
    std::fflush(stderr);
    va_end(args);
}

void setDebugLogging(bool enable) {
    bool previous = s_debug_log.exchange(enable);
    if (enable && !previous) {
        logMessage("terminal debug logging enabled");
    }
}

bool debugLogging() {
    return s_debug_log.load();
}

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
    ANI_LOG("GL %s / %s",
            reinterpret_cast<const char *>(glGetString(GL_VERSION)),
            reinterpret_cast<const char *>(glGetString(GL_RENDERER)));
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

    if (!ImGui_ImplOpenGL3_Init("#version 300 es")) {
        ANI_LOG("ImGui_ImplOpenGL3_Init failed");
        ImGui::DestroyContext();
        destroyEglContext();
        ANativeWindow_release(g_window);
        g_window = nullptr;
        return false;
    }

    initFonts();

    s_imgui_ready = true;
    ANI_LOG("ImGui backend ready, fonts %d, display %dx%d",
            io.Fonts->Fonts.Size, width, height);
    return true;
}

void shutdownRenderer() {
    if (!s_imgui_ready) {
        return;
    }
    s_imgui_ready = false;
    ImGui_ImplOpenGL3_Shutdown();
#ifdef ANI_FEATURE_IMAGES
    resetImages();
#endif
#ifdef ANI_FEATURE_VIDEO
    resetVideos();
#endif
#ifdef ANI_FEATURE_AUDIO
    resetAudios();
#endif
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
    ANI_LOG("surface created %dx%d blockSS=%d", g_display.width, g_display.height,
            g_block_ss.load() ? 1 : 0);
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

// Keep the overlay surface and touch mapping in sync with the current screen
// orientation. Without this, starting the overlay in portrait and then opening
// a landscape game leaves ImGui/drawing in portrait coordinates while touches
// arrive for landscape, so dragging feels inverted and buttons miss.
static bool refreshDisplayInfo() {
    android::ANativeWindowCreator::DisplayInfo info =
        android::ANativeWindowCreator::GetDisplayInfo();
    if (info.width <= 0 || info.height <= 0) {
        return false;
    }
    int next_rotation = info.orientation;
    if (info.width == g_display.width && info.height == g_display.height &&
        next_rotation == g_display.rotation) {
        return false;
    }
    ANI_LOG("display changed %dx%d rotation=%d -> %dx%d rotation=%d",
            g_display.width, g_display.height, g_display.rotation,
            info.width, info.height, next_rotation);
    g_display.width = info.width;
    g_display.height = info.height;
    g_display.rotation = next_rotation;
    return true;
}

void run() {
    if (const char *flag = std::getenv("ANI_DEBUG")) {
        setDebugLogging(std::strcmp(flag, "1") == 0 || std::strcmp(flag, "true") == 0 ||
                        std::strcmp(flag, "on") == 0);
    }
    ANI_LOG("android-native-imgui starting, pid %d, debug %s", getpid(),
            debugLogging() ? "on" : "off");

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
    auto last_display_check = last;
    while (g_running.load()) {
        auto now = std::chrono::steady_clock::now();
        if (now - last_display_check >= std::chrono::milliseconds(250)) {
            last_display_check = now;
            if (refreshDisplayInfo()) {
                g_force_recreate = true;
            }
        }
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
#ifdef ANI_FEATURE_IMAGES
        drawImageWindows();
#endif
#ifdef ANI_FEATURE_VIDEO
        drawVideoWindows();
#endif
#ifdef ANI_FEATURE_AUDIO
        drawAudioWindows();
#endif
        virtualKeyboard();
#ifdef ANI_FEATURE_NOTIFY
        ImGui::RenderNotifications();
#endif

        ImGui::Render();
        presentFrame();
        updateHitRects();

        android::ANativeWindowCreator::ProcessMirrorDisplay();

        now = std::chrono::steady_clock::now();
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

void debug(bool enable) {
    ani::setDebugLogging(enable);
}

#ifdef ANI_FEATURE_NOTIFY
void notify(const char *message, NotifyType type, int duration_ms) {
    ImGuiToastType toast_type = ImGuiToastType_Info;
    switch (type) {
        case NotifyType::Success: toast_type = ImGuiToastType_Success; break;
        case NotifyType::Warning: toast_type = ImGuiToastType_Warning; break;
        case NotifyType::Error: toast_type = ImGuiToastType_Error; break;
        case NotifyType::Info:
        default: toast_type = ImGuiToastType_Info; break;
    }
    ImGuiToast toast(toast_type, duration_ms);
    toast.set_content("%s", message ? message : "");
    ImGui::InsertNotification(toast);
}
#endif
