/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include "imgui_notify.h"

enum class NotifyType {
    Success = 0,
    Warning = 1,
    Error = 2,
    Info = 3
};

namespace ani {

void notify(const char *message, NotifyType type = NotifyType::Success,
            int duration_ms = 3000);

}

namespace ani::ui {

inline void notify(const char *message,
                   NotifyType type = NotifyType::Success,
                   int duration_ms = 3000) {
    ani::notify(message, type, duration_ms);
}

}
