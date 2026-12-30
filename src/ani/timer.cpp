/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/timer.h"

#include <chrono>
#include <cstddef>
#include <functional>
#include <mutex>
#include <utility>
#include <vector>

namespace ani {

namespace {

struct Entry {
    TimerId id;
    bool repeat;
    std::chrono::steady_clock::time_point due;
    std::chrono::milliseconds interval;
    std::function<void()> callback;
};

std::mutex g_mutex;
std::vector<Entry> g_entries;
TimerId g_nextId = 1;

float clampSeconds(float seconds) {
    if (!(seconds > 0.0f)) {
        return 0.0f;
    }
    if (seconds > 1000000000.0f) {
        return 1000000000.0f;
    }
    return seconds;
}

float clamp01(float value) {
    if (value < 0.0f) {
        return 0.0f;
    }
    if (value > 1.0f) {
        return 1.0f;
    }
    return value;
}

TimerId allocateIdLocked() {
    TimerId id = g_nextId++;
    if (id == kInvalidTimer) {
        g_nextId = 2;
        id = 1;
    }
    return id;
}

TimerId schedule(int milliseconds, bool repeat,
                 std::function<void()> callback) {
    if (!callback) {
        return kInvalidTimer;
    }
    long long delay = milliseconds;
    if (delay < 0) {
        delay = 0;
    }
    if (repeat && delay <= 0) {
        delay = 1;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    Entry entry;
    entry.id = allocateIdLocked();
    entry.repeat = repeat;
    entry.interval = std::chrono::milliseconds(delay);
    entry.due = std::chrono::steady_clock::now() + entry.interval;
    entry.callback = std::move(callback);
    g_entries.push_back(std::move(entry));
    return g_entries.back().id;
}

}

Timer::Timer() = default;

Timer::Timer(float seconds) : duration_(clampSeconds(seconds)) {}

float Timer::rawElapsed() const {
    if (!active_) {
        return 0.0f;
    }
    if (paused_) {
        return base_;
    }
    std::chrono::nanoseconds elapsed =
        std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() -
                                                            started_);
    return base_ + static_cast<float>(elapsed.count()) / 1000000000.0f;
}

void Timer::start() {
    base_ = 0.0f;
    started_ = Clock::now();
    active_ = true;
    paused_ = false;
}

void Timer::start(float seconds) {
    duration_ = clampSeconds(seconds);
    start();
}

void Timer::stop() {
    active_ = false;
    paused_ = false;
    base_ = 0.0f;
}

void Timer::reset() {
    stop();
}

void Timer::pause() {
    if (!active_ || paused_ || finished()) {
        return;
    }
    base_ = rawElapsed();
    paused_ = true;
}

void Timer::resume() {
    if (!active_ || !paused_) {
        return;
    }
    std::chrono::nanoseconds offset =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::duration<double>(base_));
    started_ = Clock::now() - offset;
    paused_ = false;
}

void Timer::setDuration(float seconds) {
    duration_ = clampSeconds(seconds);
}

bool Timer::running() const {
    return active_ && !paused_ && !finished();
}

bool Timer::paused() const {
    return active_ && paused_ && !finished();
}

bool Timer::finished() const {
    return active_ && rawElapsed() >= duration_;
}

float Timer::duration() const {
    return duration_;
}

float Timer::elapsed() const {
    float value = rawElapsed();
    if (value < 0.0f) {
        return 0.0f;
    }
    if (value > duration_) {
        return duration_;
    }
    return value;
}

float Timer::remaining() const {
    float value = duration_ - elapsed();
    return value > 0.0f ? value : 0.0f;
}

float Timer::progress() const {
    if (duration_ <= 0.0f) {
        return finished() ? 1.0f : 0.0f;
    }
    return clamp01(elapsed() / duration_);
}

TimerId after(int delay_ms, std::function<void()> callback) {
    return schedule(delay_ms, false, std::move(callback));
}

TimerId every(int interval_ms, std::function<void()> callback) {
    return schedule(interval_ms, true, std::move(callback));
}

bool cancelTimer(TimerId id) {
    if (id == kInvalidTimer) {
        return false;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    for (std::size_t i = 0; i < g_entries.size(); ++i) {
        if (g_entries[i].id == id) {
            g_entries.erase(g_entries.begin() +
                            static_cast<std::ptrdiff_t>(i));
            return true;
        }
    }
    return false;
}

bool timerActive(TimerId id) {
    if (id == kInvalidTimer) {
        return false;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    for (const Entry &entry : g_entries) {
        if (entry.id == id) {
            return true;
        }
    }
    return false;
}

void cancelAllTimers() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_entries.clear();
}

namespace detail {

void pumpTimers() {
    const std::chrono::steady_clock::time_point now =
        std::chrono::steady_clock::now();
    std::vector<TimerId> fired;
    for (int processed = 0; processed < 64; ++processed) {
        std::function<void()> callback;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            std::size_t index = g_entries.size();
            for (std::size_t i = 0; i < g_entries.size(); ++i) {
                Entry &entry = g_entries[i];
                if (entry.due > now) {
                    continue;
                }
                bool alreadyFired = false;
                for (TimerId id : fired) {
                    if (id == entry.id) {
                        alreadyFired = true;
                        break;
                    }
                }
                if (alreadyFired) {
                    continue;
                }
                index = i;
                break;
            }
            if (index == g_entries.size()) {
                break;
            }
            Entry &entry = g_entries[index];
            callback = entry.callback;
            if (entry.repeat) {
                fired.push_back(entry.id);
                entry.due = now + entry.interval;
            } else {
                g_entries.erase(g_entries.begin() +
                                static_cast<std::ptrdiff_t>(index));
            }
        }
        if (callback) {
            try {
                callback();
            } catch (...) {
            }
        }
    }
}

}

}
