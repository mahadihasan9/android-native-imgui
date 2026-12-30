/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/log.h"

#include <cstdarg>
#include <cstdio>

#include <unistd.h>

#include <android/log.h>

namespace {

const char *resetColor() {
    return "\033[0m";
}

void terminalLog(int priority, const char *label, const char *color, const char *format,
                 va_list args) {
    char message[2048];
    std::vsnprintf(message, sizeof(message), format, args);

    __android_log_print(priority, "android-native-imgui", "[%s] %s", label, message);

    if (isatty(STDERR_FILENO)) {
        std::fprintf(stderr, "%s[%s]%s %s\n", color, label, resetColor(), message);
    } else {
        std::fprintf(stderr, "[%s] %s\n", label, message);
    }
    std::fflush(stderr);
}

}

namespace ani {

void LOGI(const char *format, ...) {
    va_list args;
    va_start(args, format);
    terminalLog(ANDROID_LOG_INFO, "INFO", "\033[32m", format, args);
    va_end(args);
}

void LOGW(const char *format, ...) {
    va_list args;
    va_start(args, format);
    terminalLog(ANDROID_LOG_WARN, "WARN", "\033[33m", format, args);
    va_end(args);
}

void LOGE(const char *format, ...) {
    va_list args;
    va_start(args, format);
    terminalLog(ANDROID_LOG_ERROR, "ERROR", "\033[31m", format, args);
    va_end(args);
}

void LOGD(const char *format, ...) {
    va_list args;
    va_start(args, format);
    terminalLog(ANDROID_LOG_DEBUG, "DEBUG", "\033[36m", format, args);
    va_end(args);
}

}
