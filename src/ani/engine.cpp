/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/internal.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <android/log.h>
#include <android/native_window.h>

#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include "ANativeWindowCreator.h"
#include "ani/async.h"
#include "ani/ui.h"
#ifdef ANI_FEATURE_TIMER
#include "ani/timer.h"
#endif
#ifdef ANI_FEATURE_NOTIFY
#include "ani/ui/notify.h"
#endif
#ifdef ANI_FEATURE_SEARCH
#include "ani/ui/search.h"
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
static std::atomic<int> s_target_fps{60};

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
#ifdef ANI_FEATURE_SEARCH
    ImSearch::CreateContext();
#endif
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    applyTheme();

    if (!ImGui_ImplOpenGL3_Init("#version 300 es")) {
        ANI_LOG("ImGui_ImplOpenGL3_Init failed");
#ifdef ANI_FEATURE_SEARCH
        ImSearch::DestroyContext();
#endif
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
#ifdef ANI_FEATURE_SEARCH
    ImSearch::DestroyContext();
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
    if (s_imgui_ready) {
        s_imgui_ready = false;
        ImGui_ImplOpenGL3_Shutdown();
    }
    destroyEglContext();
    closeSurface();
    if (!openSurface()) {
        g_running = false;
        return;
    }
    ANativeWindow_acquire(g_window);
    if (!createEglContext()) {
        destroyEglContext();
        ANativeWindow_release(g_window);
        g_window = nullptr;
        g_running = false;
        return;
    }
    if (!ImGui_ImplOpenGL3_Init("#version 300 es")) {
        ANI_LOG("ImGui renderer re-init failed");
        destroyEglContext();
        ANativeWindow_release(g_window);
        g_window = nullptr;
        g_running = false;
        return;
    }
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2(static_cast<float>(g_display.width),
                            static_cast<float>(g_display.height));
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
    glViewport(0, 0, g_display.width, g_display.height);
    s_imgui_ready = true;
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
    while (g_running.load() && !ani::async::stopping()) {
        ani::async::pumpMain();
#ifdef ANI_FEATURE_TIMER
        ani::detail::pumpTimers();
#endif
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
        int fps = s_target_fps.load();
        long long frame_us = fps > 0 ? 1000000LL / fps : 0;
        auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(now - last).count();
        if (frame_us > 0 && elapsed < frame_us) {
            std::this_thread::sleep_for(std::chrono::microseconds(frame_us - elapsed));
        }
        last = now;
    }

#ifdef ANI_FEATURE_TIMER
    cancelAllTimers();
#endif
    async::shutdown();
    shutdownInput();
    shutdownRenderer();
    closeSurface();
    ANI_LOG("stopped");
}

void requestExit() {
    async::requestStop();
    g_running = false;
}

void setFPS(int fps) {
    if (fps < 0) {
        fps = 0;
    } else if (fps > 1000) {
        fps = 1000;
    }
    s_target_fps = fps;
}

int FPS() {
    return s_target_fps.load();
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

static bool validPackageName(const char *package) {
    if (!package || !*package) {
        return false;
    }
    for (const char *p = package; *p; ++p) {
        unsigned char c = static_cast<unsigned char>(*p);
        if (!std::isalnum(c) && *p != '.' && *p != '_') {
            return false;
        }
    }
    return true;
}

static bool resolveLauncherComponent(const char *package, std::string &component) {
    int pipe_fds[2];
    if (pipe(pipe_fds) != 0) {
        return false;
    }
    pid_t pid = fork();
    if (pid < 0) {
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        return false;
    }
    if (pid == 0) {
        close(pipe_fds[0]);
        int devnull = ::open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDERR_FILENO);
            if (devnull > STDERR_FILENO) {
                close(devnull);
            }
        }
        if (pipe_fds[1] != STDOUT_FILENO) {
            dup2(pipe_fds[1], STDOUT_FILENO);
            if (pipe_fds[1] > STDERR_FILENO) {
                close(pipe_fds[1]);
            }
        }
        execl("/system/bin/cmd", "cmd", "package", "resolve-activity",
              "--brief", "--user", "0", "-a",
              "android.intent.action.MAIN", "-c",
              "android.intent.category.LAUNCHER", package,
              static_cast<char *>(nullptr));
        _exit(127);
    }
    close(pipe_fds[1]);
    std::string output;
    char buffer[256];
    ssize_t count = 0;
    while ((count = read(pipe_fds[0], buffer, sizeof(buffer))) > 0) {
        output.append(buffer, static_cast<size_t>(count));
        if (output.size() > 4096) {
            break;
        }
    }
    close(pipe_fds[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            return false;
        }
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return false;
    }
    const std::size_t package_length = std::strlen(package);
    std::size_t start = 0;
    while (start < output.size()) {
        std::size_t end = output.find('\n', start);
        if (end == std::string::npos) {
            end = output.size();
        }
        std::string line = output.substr(start, end - start);
        while (!line.empty() &&
               (line.front() == '\r' || line.front() == ' ' || line.front() == '\t')) {
            line.erase(line.begin());
        }
        while (!line.empty() &&
               (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) {
            line.pop_back();
        }
        bool valid = line.size() > package_length + 1 &&
                     line.compare(0, package_length, package) == 0 &&
                     line[package_length] == '/';
        if (valid) {
            for (char c : line) {
                unsigned char u = static_cast<unsigned char>(c);
                if (!std::isalnum(u) && c != '.' && c != '_' && c != '$' &&
                    c != '/') {
                    valid = false;
                    break;
                }
            }
        }
        if (valid) {
            component = line;
        }
        if (end == output.size()) {
            break;
        }
        start = end + 1;
    }
    return !component.empty();
}

static bool runAmCommand(bool launch, const char *package) {
    if (!validPackageName(package)) {
        ANI_LOG("invalid package name");
        return false;
    }
    std::string component;
    bool resolved = launch && resolveLauncherComponent(package, component);
    pid_t pid = fork();
    if (pid < 0) {
        ANI_LOG("app command fork failed: %s", std::strerror(errno));
        return false;
    }
    if (pid == 0) {
        int devnull = ::open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            if (devnull > STDERR_FILENO) {
                close(devnull);
            }
        }
        if (launch) {
            if (resolved) {
                execl("/system/bin/am", "am", "start", "--user", "0", "-n",
                      component.c_str(), static_cast<char *>(nullptr));
            } else {
                execl("/system/bin/monkey", "monkey", "-p", package, "-c",
                      "android.intent.category.LAUNCHER", "1",
                      static_cast<char *>(nullptr));
            }
        } else {
            execl("/system/bin/am", "am", "force-stop", package,
                  static_cast<char *>(nullptr));
        }
        _exit(127);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            return false;
        }
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

bool appOpen(const char *package) {
    return runAmCommand(true, package);
}

bool appClose(const char *package) {
    return runAmCommand(false, package);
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
