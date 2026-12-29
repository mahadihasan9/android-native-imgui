/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/async.h"

#include <algorithm>
#include <atomic>
#include <deque>
#include <thread>
#include <vector>

namespace ani::async {

namespace {

struct Runtime {
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<detail::Job> queue;
    std::vector<std::thread> threads;
    bool started = false;
    bool stopped = false;

    std::mutex main_mutex;
    std::deque<std::function<void()>> main_queue;
};

Runtime &runtime() {
    static Runtime *instance = new Runtime();
    return *instance;
}

std::atomic<bool> &stopFlag() {
    static std::atomic<bool> flag{false};
    return flag;
}

size_t poolSize() {
    unsigned int count = std::thread::hardware_concurrency();
    if (count == 0) {
        count = 2;
    }
    return static_cast<size_t>(std::max(2u, std::min(4u, count)));
}

void workerLoop() {
    Runtime &rt = runtime();
    while (true) {
        detail::Job job;
        {
            std::unique_lock<std::mutex> lock(rt.mutex);
            rt.cv.wait(lock, [&] {
                return rt.stopped || !rt.queue.empty();
            });
            if (rt.queue.empty()) {
                if (rt.stopped) {
                    return;
                }
                continue;
            }
            job = std::move(rt.queue.front());
            rt.queue.pop_front();
        }
        if (job.run) {
            job.run();
        }
    }
}

void cancelQueue(std::deque<detail::Job> &jobs) {
    for (auto &job : jobs) {
        if (job.cancel) {
            job.cancel();
        }
    }
    jobs.clear();
}

}

bool stopping() {
    return stopFlag().load();
}

size_t workerCount() {
    return poolSize();
}

namespace detail {

bool enqueue(Job job) {
    if (!job.run || stopFlag().load()) {
        if (job.cancel) {
            job.cancel();
        }
        return false;
    }
    Runtime &rt = runtime();
    std::lock_guard<std::mutex> lock(rt.mutex);
    if (rt.stopped || stopFlag().load()) {
        if (job.cancel) {
            job.cancel();
        }
        return false;
    }
    if (!rt.started) {
        rt.started = true;
        const size_t count = poolSize();
        rt.threads.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            rt.threads.emplace_back(workerLoop);
        }
    }
    rt.queue.push_back(std::move(job));
    rt.cv.notify_one();
    return true;
}

}

bool post(std::function<void()> fn) {
    if (!fn) {
        return false;
    }
    detail::Job job;
    job.run = std::move(fn);
    return detail::enqueue(std::move(job));
}

bool postMain(std::function<void()> fn) {
    if (!fn || stopFlag().load()) {
        return false;
    }
    Runtime &rt = runtime();
    std::lock_guard<std::mutex> lock(rt.main_mutex);
    if (stopFlag().load()) {
        return false;
    }
    rt.main_queue.push_back(std::move(fn));
    return true;
}

void pumpMain() {
    Runtime &rt = runtime();
    std::deque<std::function<void()>> pending;
    {
        std::lock_guard<std::mutex> lock(rt.main_mutex);
        pending.swap(rt.main_queue);
    }
    for (auto &callback : pending) {
        if (callback) {
            callback();
        }
    }
}

void requestStop() {
    bool expected = false;
    if (!stopFlag().compare_exchange_strong(expected, true)) {
        return;
    }
    Runtime &rt = runtime();
    std::deque<detail::Job> pending;
    {
        std::lock_guard<std::mutex> lock(rt.mutex);
        rt.stopped = true;
        pending.swap(rt.queue);
    }
    cancelQueue(pending);
    rt.cv.notify_all();
    std::deque<std::function<void()>> main_pending;
    {
        std::lock_guard<std::mutex> lock(rt.main_mutex);
        main_pending.swap(rt.main_queue);
    }
    main_pending.clear();
}

void shutdown() {
    requestStop();
    Runtime &rt = runtime();
    std::vector<std::thread> threads;
    {
        std::lock_guard<std::mutex> lock(rt.mutex);
        threads.swap(rt.threads);
    }
    for (auto &thread : threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    {
        std::lock_guard<std::mutex> lock(rt.mutex);
        rt.started = false;
    }
}

}
