/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <chrono>
#include <cstdint>
#include <functional>

namespace ani {

using TimerId = std::uint64_t;
constexpr TimerId kInvalidTimer = 0;

TimerId after(int delay_ms, std::function<void()> callback);
TimerId every(int interval_ms, std::function<void()> callback);
bool cancelTimer(TimerId id);
bool timerActive(TimerId id);
void cancelAllTimers();

class Timer {
public:
    Timer();
    explicit Timer(float seconds);

    void start();
    void start(float seconds);
    void stop();
    void reset();
    void pause();
    void resume();
    void setDuration(float seconds);

    bool running() const;
    bool paused() const;
    bool finished() const;

    float duration() const;
    float elapsed() const;
    float remaining() const;
    float progress() const;

private:
    using Clock = std::chrono::steady_clock;
    float rawElapsed() const;

    float duration_ = 0.0f;
    float base_ = 0.0f;
    Clock::time_point started_{};
    bool active_ = false;
    bool paused_ = false;
};

namespace detail {
void pumpTimers();
}

}
