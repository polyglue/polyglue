#ifndef POLYGLUE_ASYNC_FUTURE_HPP
#define POLYGLUE_ASYNC_FUTURE_HPP

#include <polyglue/async.h>

#include <atomic>
#include <coroutine>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <type_traits>
#include <utility>

namespace polyglue {

// A future is both blocking and awaitable. The completion notification wakes a blocked getter or resumes
// the awaiting coroutine inline on the completing thread, so awaiting creates no thread.
template <typename T>
class Future {
   public:
    using Output = std::conditional_t<std::is_void_v<T>, void, std::optional<T>>;
    using Take = pg_status (*)(pg_token, Output*) noexcept;

    template <typename Start>
    static Future start(Start&& start, Take take) {
        auto signal = std::make_shared<Signal>();
        auto watched = std::make_unique<std::shared_ptr<Signal>>(signal);
        Future future(signal, take);
        const auto started = start(&future.operation_);

        if (started != PG_OK) {
            throw RuntimeError(started);
        }

        future.owned_ = true;
        pg_notification watch{watched.release(), wake, destroy};
        const auto registered = pg_async_watch(future.operation_, &watch);

        if (registered != PG_OK) {
            watched.reset(static_cast<std::shared_ptr<Signal>*>(watch.data));

            if (registered != PG_CLOSED_CONTEXT) {
                throw RuntimeError(registered);
            }

            signal->notify();
        }

        return future;
    }

    Future(Future&& other) noexcept : operation_(other.operation_), signal_(std::move(other.signal_)), ready_(std::move(other.ready_)), take_(other.take_), owned_(other.owned_.exchange(false)) {}

    Future& operator=(Future&& other) noexcept {
        if (this != &other) {
            reset();
            operation_ = other.operation_;
            signal_ = std::move(other.signal_);
            ready_ = std::move(other.ready_);
            take_ = other.take_;
            owned_ = other.owned_.exchange(false);
        }

        return *this;
    }

    ~Future() { reset(); }

    [[nodiscard]] bool valid() const noexcept { return owned_.load(); }

    pg_status cancel() const noexcept {
        if (!valid()) {
            return PG_INVALID_STATE;
        }

        const auto status = pg_async_cancel(operation_);
        return status == PG_STALE_HANDLE ? PG_INVALID_STATE : status;
    }

    void wait() const {
        if (!valid()) {
            throw RuntimeError(PG_INVALID_STATE);
        }

        ready_.wait();
    }

    bool await_ready() const {
        if (!valid()) {
            throw RuntimeError(PG_INVALID_STATE);
        }

        return signal_->ready();
    }

    bool await_suspend(std::coroutine_handle<> waiter) { return signal_->suspend(waiter); }

    T await_resume() { return get(); }

    T get() {
        wait();

        if constexpr (std::is_void_v<T>) {
            finish(take_(operation_, nullptr));
        } else {
            Output result;
            finish(take_(operation_, &result));

            if (!result) {
                throw RuntimeError(PG_INVALID_DESCRIPTOR);
            }

            return std::move(*result);
        }
    }

   private:
    class Signal {
       public:
        std::future<void> future() { return promise_.get_future(); }

        bool ready() {
            const std::lock_guard lock(mutex_);
            return ready_;
        }

        // Suspension is refused when completion already happened, so the coroutine continues without a race.
        bool suspend(std::coroutine_handle<> waiter) {
            const std::lock_guard lock(mutex_);

            if (ready_) {
                return false;
            }

            waiter_ = waiter;
            return true;
        }

        void notify() noexcept {
            std::coroutine_handle<> waiter;

            {
                const std::lock_guard lock(mutex_);
                ready_ = true;
                waiter = std::exchange(waiter_, {});
            }

            promise_.set_value();

            if (waiter) {
                waiter.resume();
            }
        }

       private:
        std::mutex mutex_;
        bool ready_ = false;
        std::coroutine_handle<> waiter_;
        std::promise<void> promise_;
    };

    Future(std::shared_ptr<Signal> signal, Take take) : signal_(std::move(signal)), ready_(signal_->future()), take_(take) {}

    static void PG_CALL wake(void* signal) noexcept {
        (*static_cast<std::shared_ptr<Signal>*>(signal))->notify();
    }

    static void PG_CALL destroy(void* signal) noexcept {
        const std::unique_ptr<std::shared_ptr<Signal>> owned(static_cast<std::shared_ptr<Signal>*>(signal));
    }

    void reset() noexcept {
        if (owned_.exchange(false)) {
            pg_async_operation_release(operation_);
        }

        ready_ = {};
    }

    void finish(pg_status status) {
        reset();

        if (status != PG_OK) {
            throw RuntimeError(status);
        }
    }

    pg_token operation_{};
    std::shared_ptr<Signal> signal_;
    std::future<void> ready_;
    Take take_;
    std::atomic<bool> owned_ = false;
};

}  // namespace polyglue

#endif
