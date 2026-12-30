/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <type_traits>
#include <utility>

namespace ani::async {

bool stopping();
size_t workerCount();

namespace detail {

struct Job {
    std::function<void()> run;
    std::function<void()> cancel;
};

bool enqueue(Job job);

template <typename T>
struct TaskState {
    enum class Status { Pending, Success, Failed, Cancelled };

    mutable std::mutex mutex;
    std::condition_variable cv;
    Status status = Status::Pending;
    bool consumed = false;
    std::optional<T> value;
    std::exception_ptr error;

    void succeed(T result) {
        std::lock_guard<std::mutex> lock(mutex);
        if (status != Status::Pending) {
            return;
        }
        value = std::move(result);
        status = Status::Success;
        cv.notify_all();
    }

    void fail(std::exception_ptr failure) {
        std::lock_guard<std::mutex> lock(mutex);
        if (status != Status::Pending) {
            return;
        }
        error = std::move(failure);
        status = Status::Failed;
        cv.notify_all();
    }

    void cancel() {
        std::lock_guard<std::mutex> lock(mutex);
        if (status != Status::Pending) {
            return;
        }
        status = Status::Cancelled;
        cv.notify_all();
    }
};

template <>
struct TaskState<void> {
    enum class Status { Pending, Success, Failed, Cancelled };

    mutable std::mutex mutex;
    std::condition_variable cv;
    Status status = Status::Pending;
    bool consumed = false;
    std::exception_ptr error;

    void succeed() {
        std::lock_guard<std::mutex> lock(mutex);
        if (status != Status::Pending) {
            return;
        }
        status = Status::Success;
        cv.notify_all();
    }

    void fail(std::exception_ptr failure) {
        std::lock_guard<std::mutex> lock(mutex);
        if (status != Status::Pending) {
            return;
        }
        error = std::move(failure);
        status = Status::Failed;
        cv.notify_all();
    }

    void cancel() {
        std::lock_guard<std::mutex> lock(mutex);
        if (status != Status::Pending) {
            return;
        }
        status = Status::Cancelled;
        cv.notify_all();
    }
};

}

template <typename T>
class Task {
public:
    using State = detail::TaskState<T>;

    Task() = default;
    explicit Task(std::shared_ptr<State> state) : state_(std::move(state)) {}

    bool valid() const {
        return state_ != nullptr;
    }

    explicit operator bool() const {
        return valid();
    }

    bool ready() const {
        if (!state_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(state_->mutex);
        return state_->status != State::Status::Pending;
    }

    bool pending() const {
        return valid() && !ready();
    }

    bool succeeded() const {
        if (!state_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(state_->mutex);
        return state_->status == State::Status::Success;
    }

    bool failed() const {
        if (!state_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(state_->mutex);
        return state_->status == State::Status::Failed;
    }

    bool cancelled() const {
        if (!state_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(state_->mutex);
        return state_->status == State::Status::Cancelled;
    }

    bool waitFor(int timeout_ms) const {
        if (!state_) {
            return false;
        }
        std::unique_lock<std::mutex> lock(state_->mutex);
        if (state_->status != State::Status::Pending) {
            return true;
        }
        if (timeout_ms < 0) {
            state_->cv.wait(lock, [&] {
                return state_->status != State::Status::Pending;
            });
            return true;
        }
        return state_->cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [&] {
            return state_->status != State::Status::Pending;
        });
    }

    void wait() const {
        waitFor(-1);
    }

    bool take(T &out) {
        if (!state_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (state_->status == State::Status::Pending) {
            return false;
        }
        bool ok = state_->status == State::Status::Success &&
                  !state_->consumed && state_->value.has_value();
        if (ok) {
            out = std::move(*state_->value);
            state_->value.reset();
        }
        state_->consumed = true;
        return ok;
    }

    T get() {
        if (!state_) {
            return T{};
        }
        std::unique_lock<std::mutex> lock(state_->mutex);
        state_->cv.wait(lock, [&] {
            return state_->status != State::Status::Pending;
        });
        if (state_->status == State::Status::Failed && state_->error) {
            std::exception_ptr failure = state_->error;
            lock.unlock();
            std::rethrow_exception(failure);
        }
        if (state_->status != State::Status::Success || !state_->value.has_value()) {
            state_->consumed = true;
            return T{};
        }
        state_->consumed = true;
        T result = std::move(*state_->value);
        state_->value.reset();
        return result;
    }

    void reset() {
        state_.reset();
    }

private:
    std::shared_ptr<State> state_;
};

template <>
class Task<void> {
public:
    using State = detail::TaskState<void>;

    Task() = default;
    explicit Task(std::shared_ptr<State> state) : state_(std::move(state)) {}

    bool valid() const {
        return state_ != nullptr;
    }

    explicit operator bool() const {
        return valid();
    }

    bool ready() const {
        if (!state_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(state_->mutex);
        return state_->status != State::Status::Pending;
    }

    bool pending() const {
        return valid() && !ready();
    }

    bool succeeded() const {
        if (!state_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(state_->mutex);
        return state_->status == State::Status::Success;
    }

    bool failed() const {
        if (!state_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(state_->mutex);
        return state_->status == State::Status::Failed;
    }

    bool cancelled() const {
        if (!state_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(state_->mutex);
        return state_->status == State::Status::Cancelled;
    }

    bool waitFor(int timeout_ms) const {
        if (!state_) {
            return false;
        }
        std::unique_lock<std::mutex> lock(state_->mutex);
        if (state_->status != State::Status::Pending) {
            return true;
        }
        if (timeout_ms < 0) {
            state_->cv.wait(lock, [&] {
                return state_->status != State::Status::Pending;
            });
            return true;
        }
        return state_->cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [&] {
            return state_->status != State::Status::Pending;
        });
    }

    void wait() const {
        waitFor(-1);
    }

    bool take() {
        if (!state_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (state_->status == State::Status::Pending) {
            return false;
        }
        bool ok = state_->status == State::Status::Success && !state_->consumed;
        state_->consumed = true;
        return ok;
    }

    void get() {
        if (!state_) {
            return;
        }
        std::unique_lock<std::mutex> lock(state_->mutex);
        state_->cv.wait(lock, [&] {
            return state_->status != State::Status::Pending;
        });
        if (state_->status == State::Status::Failed && state_->error) {
            std::exception_ptr failure = state_->error;
            lock.unlock();
            std::rethrow_exception(failure);
        }
        state_->consumed = true;
    }

    void reset() {
        state_.reset();
    }

private:
    std::shared_ptr<State> state_;
};

bool post(std::function<void()> fn);
bool postMain(std::function<void()> fn);
void pumpMain();
void requestStop();
void shutdown();

namespace detail {

template <typename F>
struct ResultOf {
    using Callable = typename std::decay<F>::type;
    using type = typename std::decay<decltype(std::declval<Callable &>()())>::type;
};

template <typename Result>
struct CompleteTask {
    template <typename Callable, typename State>
    static void run(Callable &callable, const std::shared_ptr<State> &state) {
        Result result = callable();
        state->succeed(std::move(result));
    }
};

template <>
struct CompleteTask<void> {
    template <typename Callable, typename State>
    static void run(Callable &callable, const std::shared_ptr<State> &state) {
        callable();
        state->succeed();
    }
};

template <typename Result>
struct CompleteCallback {
    template <typename Callable, typename Done>
    static void run(Callable &callable, Done &done) {
        Result result = callable();
        if (done) {
            postMain([done = std::move(done), result = std::move(result)]() mutable {
                done(std::move(result));
            });
        }
    }
};

template <>
struct CompleteCallback<void> {
    template <typename Callable, typename Done>
    static void run(Callable &callable, Done &done) {
        callable();
        if (done) {
            postMain([done = std::move(done)]() mutable {
                done();
            });
        }
    }
};

}

template <typename F>
auto run(F &&fn) -> Task<typename detail::ResultOf<F>::type> {
    using Callable = typename std::decay<F>::type;
    using Result = typename detail::ResultOf<F>::type;
    using State = detail::TaskState<Result>;

    auto state = std::make_shared<State>();
    detail::Job job;
    job.run = [callable = Callable(std::forward<F>(fn)), state]() mutable {
        try {
            detail::CompleteTask<Result>::run(callable, state);
        } catch (...) {
            state->fail(std::current_exception());
        }
    };
    job.cancel = [state]() {
        state->cancel();
    };
    if (!detail::enqueue(std::move(job))) {
        state->cancel();
    }
    return Task<Result>(std::move(state));
}

template <typename F, typename Callback>
bool run(F &&fn, Callback &&callback) {
    using Callable = typename std::decay<F>::type;
    using Result = typename detail::ResultOf<F>::type;
    using Done = typename std::decay<Callback>::type;

    Callable callable(std::forward<F>(fn));
    Done done(std::forward<Callback>(callback));

    detail::Job job;
    job.run = [callable = std::move(callable), done = std::move(done)]() mutable {
        try {
            detail::CompleteCallback<Result>::run(callable, done);
        } catch (...) {
        }
    };
    return detail::enqueue(std::move(job));
}

template <typename F>
bool post(F &&fn) {
    using Callable = typename std::decay<F>::type;
    detail::Job job;
    job.run = Callable(std::forward<F>(fn));
    return detail::enqueue(std::move(job));
}

}
