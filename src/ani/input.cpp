/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/internal.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <android/log.h>

#define ANI_LOG(...) ::ani::logMessage(__VA_ARGS__)

namespace ani {

static std::mutex s_queue_mutex;
static std::vector<QueuedInput> s_queue;
static std::mutex s_hit_mutex;
static std::vector<HitRect> s_hit_rects;

static std::atomic<bool> s_input_running{false};
static std::thread s_input_thread;

struct TouchSlot {
    bool down = false;
    bool classified = false;
    bool blocked = false;
    int tracking_id = -1;
    float raw_x = 0.0f;
    float raw_y = 0.0f;
};

struct InputDevice {
    int fd = -1;
    bool is_touch = false;
    bool is_keyboard = false;
    bool mt_b = false;
    bool grabbed = false;
    bool shift = false;
    int uinput_fd = -1;
    int abs_min_x = 0;
    int abs_max_x = 0;
    int abs_min_y = 0;
    int abs_max_y = 0;
    int current_slot = 0;
    bool gesture_active = false;
    bool gesture_blocked = false;
    bool gesture_keyboard = false;
    bool last_button = false;
    bool has_position = false;
    float last_x = 0.0f;
    float last_y = 0.0f;
    std::array<TouchSlot, 10> slots{};
    std::vector<input_event> batch;
};

static std::vector<InputDevice> s_devices;

static void push(const QueuedInput &event) {
    std::lock_guard<std::mutex> lock(s_queue_mutex);
    if (s_queue.size() > 4096) {
        s_queue.erase(s_queue.begin(), s_queue.begin() + 1024);
    }
    s_queue.push_back(event);
}

static bool hasAbs(int fd, int code) {
    uint8_t bits[(ABS_CNT + 7) / 8] = {0};
    if (ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(bits)), bits) < 0) {
        return false;
    }
    return (bits[code / 8] >> (code % 8)) & 1;
}

static bool hasKey(int fd, int code) {
    uint8_t bits[(KEY_CNT + 7) / 8] = {0};
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(bits)), bits) < 0) {
        return false;
    }
    return (bits[code / 8] >> (code % 8)) & 1;
}

static int normalizeRotation(int value) {
    return ((value % 360) + 360) % 360;
}

int touchRotation() {
    if (const char *value = std::getenv("ANI_TOUCH_ROTATION")) {
        return normalizeRotation(std::atoi(value));
    }
    // SurfaceFlinger reports the display rotation as 0/1/2/3 (x90 degrees).
    // Use it automatically so rooted overlays do not require an env variable.
    int rotation = g_display.rotation;
    if (rotation > 3 && rotation % 90 == 0) {
        return normalizeRotation(rotation);
    }
    if (rotation >= 0 && rotation <= 3) {
        return normalizeRotation(rotation * 90);
    }
    return 0;
}

static ImVec2 mapTouch(const InputDevice &device, float raw_x, float raw_y) {
    float width = static_cast<float>(std::max(1, device.abs_max_x - device.abs_min_x));
    float height = static_cast<float>(std::max(1, device.abs_max_y - device.abs_min_y));
    float nx = std::clamp((raw_x - device.abs_min_x) / width, 0.0f, 1.0f);
    float ny = std::clamp((raw_y - device.abs_min_y) / height, 0.0f, 1.0f);

    int rotation = touchRotation();
    if (rotation == 0 && !std::getenv("ANI_TOUCH_ROTATION")) {
        const bool raw_landscape = (device.abs_max_x - device.abs_min_x) >
                                   (device.abs_max_y - device.abs_min_y);
        const bool screen_landscape = g_display.width > g_display.height;
        if (raw_landscape != screen_landscape) {
            rotation = screen_landscape ? 90 : 270;
        }
    }
    rotation = normalizeRotation(rotation);

    switch (rotation) {
        case 90:
            std::swap(nx, ny);
            ny = 1.0f - ny;
            break;
        case 180:
            nx = 1.0f - nx;
            ny = 1.0f - ny;
            break;
        case 270:
            std::swap(nx, ny);
            nx = 1.0f - nx;
            break;
        default:
            break;
    }

    return ImVec2(nx * static_cast<float>(g_display.width),
                  ny * static_cast<float>(g_display.height));
}

static int createVirtualTouch(const InputDevice &device) {
    int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        return -1;
    }

    ioctl(fd, UI_SET_EVBIT, EV_SYN);
    ioctl(fd, UI_SET_EVBIT, EV_ABS);
    ioctl(fd, UI_SET_EVBIT, EV_KEY);
    ioctl(fd, UI_SET_ABSBIT, ABS_X);
    ioctl(fd, UI_SET_ABSBIT, ABS_Y);
    ioctl(fd, UI_SET_ABSBIT, ABS_MT_POSITION_X);
    ioctl(fd, UI_SET_ABSBIT, ABS_MT_POSITION_Y);
    ioctl(fd, UI_SET_ABSBIT, ABS_MT_SLOT);
    ioctl(fd, UI_SET_ABSBIT, ABS_MT_TRACKING_ID);
    ioctl(fd, UI_SET_KEYBIT, BTN_TOUCH);
    ioctl(fd, UI_SET_KEYBIT, BTN_TOOL_FINGER);
    ioctl(fd, UI_SET_PROPBIT, INPUT_PROP_DIRECT);

    uinput_user_dev user_device{};
    std::snprintf(user_device.name, UINPUT_MAX_NAME_SIZE, "android-native-imgui-touch");
    user_device.id.bustype = BUS_VIRTUAL;
    user_device.id.vendor = 0x1209;
    user_device.id.product = 0x0001;
    user_device.id.version = 1;

    user_device.absmin[ABS_X] = device.abs_min_x;
    user_device.absmax[ABS_X] = device.abs_max_x;
    user_device.absmin[ABS_Y] = device.abs_min_y;
    user_device.absmax[ABS_Y] = device.abs_max_y;
    user_device.absmin[ABS_MT_POSITION_X] = device.abs_min_x;
    user_device.absmax[ABS_MT_POSITION_X] = device.abs_max_x;
    user_device.absmin[ABS_MT_POSITION_Y] = device.abs_min_y;
    user_device.absmax[ABS_MT_POSITION_Y] = device.abs_max_y;
    user_device.absmin[ABS_MT_SLOT] = 0;
    user_device.absmax[ABS_MT_SLOT] = 9;
    user_device.absmin[ABS_MT_TRACKING_ID] = 0;
    user_device.absmax[ABS_MT_TRACKING_ID] = 65535;

    if (write(fd, &user_device, sizeof(user_device)) < 0) {
        close(fd);
        return -1;
    }
    if (ioctl(fd, UI_DEV_CREATE) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static void openDevices() {
    DIR *dir = opendir("/dev/input");
    if (!dir) {
        ANI_LOG("cannot open /dev/input");
        return;
    }

    dirent *entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        if (std::strncmp(entry->d_name, "event", 5) != 0) {
            continue;
        }

        std::string path = std::string("/dev/input/") + entry->d_name;
        int fd = open(path.c_str(), O_RDWR | O_NONBLOCK);
        if (fd < 0) {
            fd = open(path.c_str(), O_RDONLY | O_NONBLOCK);
        }
        if (fd < 0) {
            continue;
        }

        InputDevice device;
        device.fd = fd;
        device.is_touch = hasAbs(fd, ABS_MT_POSITION_X) && hasAbs(fd, ABS_MT_POSITION_Y);
        device.mt_b = device.is_touch && hasAbs(fd, ABS_MT_SLOT);
        if (!device.is_touch) {
            device.is_touch = hasAbs(fd, ABS_X) && hasAbs(fd, ABS_Y) && hasKey(fd, BTN_TOUCH);
        }
        device.is_keyboard = !device.is_touch && hasKey(fd, KEY_A) && hasKey(fd, KEY_SPACE);

        if (!device.is_touch && !device.is_keyboard) {
            close(fd);
            continue;
        }

        if (device.is_touch) {
            input_absinfo abs_x{};
            input_absinfo abs_y{};
            ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &abs_x);
            ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &abs_y);
            if (abs_x.maximum <= abs_x.minimum || abs_y.maximum <= abs_y.minimum) {
                ioctl(fd, EVIOCGABS(ABS_X), &abs_x);
                ioctl(fd, EVIOCGABS(ABS_Y), &abs_y);
            }
            device.abs_min_x = abs_x.minimum;
            device.abs_max_x = abs_x.maximum;
            device.abs_min_y = abs_y.minimum;
            device.abs_max_y = abs_y.maximum;
            if (device.abs_max_x <= 0 || device.abs_max_y <= 0) {
                close(fd);
                continue;
            }

            device.uinput_fd = createVirtualTouch(device);
            if (device.uinput_fd >= 0 && ioctl(fd, EVIOCGRAB, 1) == 0) {
                device.grabbed = true;
            } else if (device.uinput_fd >= 0) {
                close(device.uinput_fd);
                device.uinput_fd = -1;
            }
            ANI_LOG("%s touch mt_b=%d range=%d..%d,%d..%d grab=%d uinput=%d",
                    path.c_str(), device.mt_b, device.abs_min_x, device.abs_max_x,
                    device.abs_min_y, device.abs_max_y, device.grabbed ? 1 : 0,
                    device.uinput_fd);
        } else {
            ANI_LOG("%s keyboard", path.c_str());
        }

        s_devices.push_back(std::move(device));
    }
    closedir(dir);
}

static ImGuiKey linuxKeyToImGui(int code) {
    if (code >= KEY_A && code <= KEY_Z) {
        return static_cast<ImGuiKey>(ImGuiKey_A + (code - KEY_A));
    }
    if (code >= KEY_0 && code <= KEY_9) {
        return static_cast<ImGuiKey>(ImGuiKey_0 + (code - KEY_0));
    }
    switch (code) {
        case KEY_SPACE: return ImGuiKey_Space;
        case KEY_ENTER: return ImGuiKey_Enter;
        case KEY_KPENTER: return ImGuiKey_KeypadEnter;
        case KEY_BACKSPACE: return ImGuiKey_Backspace;
        case KEY_TAB: return ImGuiKey_Tab;
        case KEY_ESC: return ImGuiKey_Escape;
        case KEY_DELETE: return ImGuiKey_Delete;
        case KEY_INSERT: return ImGuiKey_Insert;
        case KEY_HOME: return ImGuiKey_Home;
        case KEY_END: return ImGuiKey_End;
        case KEY_PAGEUP: return ImGuiKey_PageUp;
        case KEY_PAGEDOWN: return ImGuiKey_PageDown;
        case KEY_LEFT: return ImGuiKey_LeftArrow;
        case KEY_RIGHT: return ImGuiKey_RightArrow;
        case KEY_UP: return ImGuiKey_UpArrow;
        case KEY_DOWN: return ImGuiKey_DownArrow;
        case KEY_LEFTSHIFT:
        case KEY_RIGHTSHIFT: return ImGuiKey_LeftShift;
        case KEY_LEFTCTRL:
        case KEY_RIGHTCTRL: return ImGuiKey_LeftCtrl;
        case KEY_LEFTALT:
        case KEY_RIGHTALT: return ImGuiKey_LeftAlt;
        case KEY_MINUS: return ImGuiKey_Minus;
        case KEY_EQUAL: return ImGuiKey_Equal;
        case KEY_LEFTBRACE: return ImGuiKey_LeftBracket;
        case KEY_RIGHTBRACE: return ImGuiKey_RightBracket;
        case KEY_BACKSLASH: return ImGuiKey_Backslash;
        case KEY_SEMICOLON: return ImGuiKey_Semicolon;
        case KEY_APOSTROPHE: return ImGuiKey_Apostrophe;
        case KEY_GRAVE: return ImGuiKey_GraveAccent;
        case KEY_COMMA: return ImGuiKey_Comma;
        case KEY_DOT: return ImGuiKey_Period;
        case KEY_SLASH: return ImGuiKey_Slash;
        default: return ImGuiKey_None;
    }
}

static unsigned int linuxKeyToChar(int code, bool shift) {
    if (code >= KEY_A && code <= KEY_Z) {
        char c = static_cast<char>('a' + (code - KEY_A));
        return static_cast<unsigned int>(shift ? (c - 'a' + 'A') : c);
    }
    if (code >= KEY_0 && code <= KEY_9) {
        static const char *normal = "0123456789";
        static const char *shifted = ")!@#$%^&*(";
        int index = code - KEY_0;
        return static_cast<unsigned int>(shift ? shifted[index] : normal[index]);
    }
    switch (code) {
        case KEY_SPACE: return ' ';
        case KEY_MINUS: return shift ? '_' : '-';
        case KEY_EQUAL: return shift ? '+' : '=';
        case KEY_LEFTBRACE: return shift ? '{' : '[';
        case KEY_RIGHTBRACE: return shift ? '}' : ']';
        case KEY_BACKSLASH: return shift ? '|' : '\\';
        case KEY_SEMICOLON: return shift ? ':' : ';';
        case KEY_APOSTROPHE: return shift ? '"' : '\'';
        case KEY_GRAVE: return shift ? '~' : '`';
        case KEY_COMMA: return shift ? '<' : ',';
        case KEY_DOT: return shift ? '>' : '.';
        case KEY_SLASH: return shift ? '?' : '/';
        default: return 0;
    }
}

static void reportTouch(InputDevice &device) {
    bool any_down = false;
    int primary = -1;
    for (int i = 0; i < static_cast<int>(device.slots.size()); ++i) {
        if (device.slots[i].down) {
            any_down = true;
            if (primary < 0) {
                primary = i;
            }
        }
    }

    if (!device.gesture_active && any_down) {
        device.gesture_active = true;
        device.gesture_blocked = false;
        device.gesture_keyboard = false;
        if (primary >= 0) {
            const TouchSlot &slot = device.slots[primary];
            ImVec2 point = mapTouch(device, slot.raw_x, slot.raw_y);
            if (isPointOnKeyboard(point.x, point.y)) {
                device.gesture_keyboard = true;
                QueuedInput tap;
                tap.kind = QueuedInput::Tap;
                tap.x = point.x;
                tap.y = point.y;
                push(tap);
            } else if (!g_touch_through.load() && isPointOnMenu(point.x, point.y)) {
                device.gesture_blocked = true;
            }
            ANI_LOG("gesture start %.0f,%.0f keyboard=%d blocked=%d touchThrough=%d",
                    point.x, point.y, device.gesture_keyboard ? 1 : 0,
                    device.gesture_blocked ? 1 : 0, g_touch_through.load() ? 1 : 0);
        }
    }

    if (primary >= 0) {
        TouchSlot &slot = device.slots[primary];
        ImVec2 point = mapTouch(device, slot.raw_x, slot.raw_y);
        device.last_x = point.x;
        device.last_y = point.y;

        QueuedInput move;
        move.kind = QueuedInput::MousePos;
        move.x = point.x;
        move.y = point.y;
        push(move);

        if (!device.last_button && !device.gesture_keyboard) {
            QueuedInput down;
            down.kind = QueuedInput::MouseButton;
            down.button = 0;
            down.down = true;
            down.x = point.x;
            down.y = point.y;
            push(down);
            device.last_button = true;
        }
    } else if (device.last_button) {
        QueuedInput up;
        up.kind = QueuedInput::MouseButton;
        up.button = 0;
        up.down = false;
        up.x = device.last_x;
        up.y = device.last_y;
        push(up);
        device.last_button = false;
    }

    if (device.uinput_fd >= 0 && !device.gesture_blocked && !device.gesture_keyboard &&
        !device.batch.empty()) {
        write(device.uinput_fd, device.batch.data(), device.batch.size() * sizeof(input_event));
    }
    device.batch.clear();

    if (device.gesture_active && !any_down) {
        keyboardRelease();
        device.gesture_active = false;
        device.gesture_blocked = false;
        device.gesture_keyboard = false;
    }
}

static void handleTouchEvent(InputDevice &device, const input_event &event) {
    device.batch.push_back(event);

    if (event.type == EV_ABS) {
        if (event.code == ABS_MT_SLOT) {
            if (event.value >= 0 && event.value < static_cast<int>(device.slots.size())) {
                device.current_slot = event.value;
            }
            return;
        }
        TouchSlot *slot = nullptr;
        if (event.code == ABS_MT_TRACKING_ID) {
            if (device.current_slot < 0 || device.current_slot >= static_cast<int>(device.slots.size())) {
                return;
            }
            slot = &device.slots[device.current_slot];
        } else if (event.code == ABS_MT_POSITION_X || event.code == ABS_MT_POSITION_Y) {
            if (device.mt_b) {
                if (device.current_slot < 0 ||
                    device.current_slot >= static_cast<int>(device.slots.size())) {
                    return;
                }
                slot = &device.slots[device.current_slot];
            } else {
                slot = &device.slots[0];
            }
        } else if (event.code == ABS_X || event.code == ABS_Y) {
            if (device.mt_b) {
                return;
            }
            slot = &device.slots[0];
        }

        if (!slot) {
            return;
        }

        if (event.code == ABS_MT_TRACKING_ID) {
            slot->tracking_id = event.value;
            slot->down = event.value != -1;
            slot->classified = false;
            if (!slot->down) {
                slot->blocked = false;
            }
        } else if (event.code == ABS_MT_POSITION_X || event.code == ABS_X) {
            slot->raw_x = static_cast<float>(event.value);
            device.has_position = true;
        } else if (event.code == ABS_MT_POSITION_Y || event.code == ABS_Y) {
            slot->raw_y = static_cast<float>(event.value);
            device.has_position = true;
        }
    } else if (event.type == EV_KEY && event.code == BTN_TOUCH) {
        if (!device.mt_b) {
            device.slots[0].down = event.value != 0;
            device.slots[0].classified = false;
        }
        if (event.value == 0) {
            for (auto &slot : device.slots) {
                if (slot.down) {
                    slot.down = false;
                }
            }
        }
    } else if (event.type == EV_SYN && event.code == SYN_REPORT) {
        reportTouch(device);
    }
}

static void handleKeyEvent(InputDevice &device, const input_event &event) {
    if (event.type != EV_KEY) {
        return;
    }

    bool down = event.value == 1;
    bool up = event.value == 0;
    if (!down && !up) {
        return;
    }

    if (event.code == KEY_LEFTSHIFT || event.code == KEY_RIGHTSHIFT) {
        device.shift = down;
    }

    ImGuiKey key = linuxKeyToImGui(event.code);
    if (key != ImGuiKey_None) {
        QueuedInput queued;
        queued.kind = QueuedInput::Key;
        queued.key = static_cast<int>(key);
        queued.down = down;
        push(queued);
    }

    if (down) {
        unsigned int codepoint = linuxKeyToChar(event.code, device.shift);
        if (codepoint != 0) {
            QueuedInput queued;
            queued.kind = QueuedInput::Char;
            queued.codepoint = codepoint;
            push(queued);
        }
    }
}

static void inputLoop() {
    std::vector<pollfd> fds;
    while (s_input_running.load()) {
        fds.clear();
        for (auto &device : s_devices) {
            fds.push_back({device.fd, POLLIN, 0});
        }
        if (fds.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            continue;
        }

        int ready = poll(fds.data(), fds.size(), 50);
        if (ready <= 0) {
            continue;
        }

        for (size_t i = 0; i < s_devices.size(); ++i) {
            if (!(fds[i].revents & POLLIN)) {
                continue;
            }
            input_event events[64];
            ssize_t count = read(s_devices[i].fd, events, sizeof(events));
            if (count <= 0) {
                continue;
            }
            size_t total = static_cast<size_t>(count) / sizeof(input_event);
            for (size_t j = 0; j < total; ++j) {
                if (s_devices[i].is_touch) {
                    handleTouchEvent(s_devices[i], events[j]);
                } else {
                    handleKeyEvent(s_devices[i], events[j]);
                }
            }
        }
    }
}

void initInput() {
    if (s_input_running.exchange(true)) {
        return;
    }
    openDevices();
    if (s_devices.empty()) {
        ANI_LOG("no input devices found; run as root");
        s_input_running = false;
        return;
    }
    ANI_LOG("input devices: %zu", s_devices.size());
    s_input_thread = std::thread(inputLoop);
    ANI_LOG("input thread started");
}

void shutdownInput() {
    if (!s_input_running.exchange(false)) {
        return;
    }
    if (s_input_thread.joinable()) {
        s_input_thread.join();
    }
    for (auto &device : s_devices) {
        if (device.uinput_fd >= 0) {
            ioctl(device.uinput_fd, UI_DEV_DESTROY);
            close(device.uinput_fd);
        }
        if (device.grabbed) {
            ioctl(device.fd, EVIOCGRAB, 0);
        }
        close(device.fd);
    }
    s_devices.clear();
    ANI_LOG("input stopped");
}

void drainInput(ImGuiIO &io) {
    static std::vector<QueuedInput> carry;
    std::vector<QueuedInput> events;
    {
        std::lock_guard<std::mutex> lock(s_queue_mutex);
        events.swap(s_queue);
    }
    if (!carry.empty()) {
        events.insert(events.begin(), carry.begin(), carry.end());
        carry.clear();
    }

    bool pressed[3] = {false, false, false};
    for (const auto &event : events) {
        if (event.kind == QueuedInput::MouseButton) {
            if (event.down) {
                if (event.button >= 0 && event.button < 3) {
                    pressed[event.button] = true;
                }
            } else if (event.button >= 0 && event.button < 3 && pressed[event.button]) {
                carry.push_back(event);
                continue;
            }
        }

        switch (event.kind) {
            case QueuedInput::MousePos:
                io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
                io.AddMousePosEvent(event.x, event.y);
                keyboardMove(event.x, event.y);
                break;
            case QueuedInput::MouseButton:
                io.AddMouseButtonEvent(event.button, event.down);
                if (!event.down) {
                    keyboardRelease();
                }
                break;
            case QueuedInput::MouseWheel:
                io.AddMouseWheelEvent(event.x, event.y);
                break;
            case QueuedInput::Key:
                io.AddKeyEvent(static_cast<ImGuiKey>(event.key), event.down);
                break;
            case QueuedInput::Char:
                io.AddInputCharacter(event.codepoint);
                break;
            case QueuedInput::Tap:
                keyboardTap(event.x, event.y);
                break;
        }
    }
}

void updateHitRects() {
    std::vector<HitRect> rects;
    ImGuiContext *context = ImGui::GetCurrentContext();
    if (context) {
        float padding = ImGui::GetStyle().WindowBorderHoverPadding;
        for (int i = 0; i < context->Windows.Size; ++i) {
            ImGuiWindow *window = context->Windows[i];
            if (!window || !window->Active || window->Hidden || window->IsFallbackWindow) {
                continue;
            }
            if (window->Flags & (ImGuiWindowFlags_NoMouseInputs | ImGuiWindowFlags_NoInputs)) {
                continue;
            }
            ImRect rect = window->Rect();
            HitRect item;
            item.x0 = rect.Min.x - padding;
            item.y0 = rect.Min.y - padding;
            item.x1 = rect.Max.x + padding;
            item.y1 = rect.Max.y + padding;
            rects.push_back(item);
        }
    }

    std::lock_guard<std::mutex> lock(s_hit_mutex);
    s_hit_rects.swap(rects);
}

bool isPointOnMenu(float x, float y) {
    std::lock_guard<std::mutex> lock(s_hit_mutex);
    for (const auto &rect : s_hit_rects) {
        if (x >= rect.x0 && x <= rect.x1 && y >= rect.y0 && y <= rect.y1) {
            return true;
        }
    }
    return false;
}

}
