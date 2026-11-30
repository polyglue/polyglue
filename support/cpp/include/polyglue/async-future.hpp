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
    using Take = polyglue_status (*)(polyglue_token, Output*) noexcept;

    template <typename Start>
    static Future start(Start&& start, Take take) {
        auto signal = std::make_shared<Signal>();
        auto watched = std::make_unique<std::shared_ptr<Signal>>(signal);
        Future future(signal, take);
        const auto started = start(&future.operation);

        if (started != POLYGLUE_OK) {
            throw RuntimeError(started);
        }

        future.stored_owned = true;
        polyglue_notification watch{watched.release(), wake, destroy};
        const auto registered = polyglue_async_watch(future.operation, &watch);

        if (registered != POLYGLUE_OK) {
            watched.reset(static_cast<std::shared_ptr<Signal>*>(watch.data));

            if (registered != POLYGLUE_CLOSED_CONTEXT) {
                throw RuntimeError(registered);
            }

            signal->notify();
        }

        return future;
    }

    Future(Future&& other) noexcept : operation(other.operation), stored_signal(std::move(other.stored_signal)), stored_ready(std::move(other.stored_ready)), stored_take(other.stored_take), stored_owned(other.stored_owned.exchange(false)) {}

    Future& operator=(Future&& other) noexcept {
        if (this != &other) {
            reset();
            operation = other.operation;
            stored_signal = std::move(other.stored_signal);
            stored_ready = std::move(other.stored_ready);
            stored_take = other.stored_take;
            stored_owned = other.stored_owned.exchange(false);
        }

        return *this;
    }

    ~Future() { reset(); }

    [[nodiscard]] bool valid() const noexcept { return stored_owned.load(); }

    polyglue_status cancel() const noexcept {
        if (!valid()) {
            return POLYGLUE_INVALID_STATE;
        }

        const auto status = polyglue_async_cancel(operation);
        return status == POLYGLUE_STALE_HANDLE ? POLYGLUE_INVALID_STATE : status;
    }

    void wait() const {
        if (!valid()) {
            throw RuntimeError(POLYGLUE_INVALID_STATE);
        }

        stored_ready.wait();
    }

    bool await_ready() const {
        if (!valid()) {
            throw RuntimeError(POLYGLUE_INVALID_STATE);
        }

        return stored_signal->ready();
    }

    bool await_suspend(std::coroutine_handle<> waiter) { return stored_signal->suspend(waiter); }

    T await_resume() { return get(); }

    T get() {
        wait();

        if constexpr (std::is_void_v<T>) {
            finish(stored_take(operation, nullptr));
        } else {
            Output result;
            finish(stored_take(operation, &result));

            if (!result) {
                throw RuntimeError(POLYGLUE_INVALID_DESCRIPTOR);
            }

            return std::move(*result);
        }
    }

   private:
    class Signal {
       public:
        std::future<void> future() { return stored_promise.get_future(); }

        bool ready() {
            const std::lock_guard lock(stored_mutex);
            return stored_ready;
        }

        // Suspension is refused when completion already happened, so the coroutine continues without a race.
        bool suspend(std::coroutine_handle<> waiter) {
            const std::lock_guard lock(stored_mutex);

            if (stored_ready) {
                return false;
            }

            stored_waiter = waiter;
            return true;
        }

        void notify() noexcept {
            std::coroutine_handle<> waiter;

            {
                const std::lock_guard lock(stored_mutex);
                stored_ready = true;
                waiter = std::exchange(stored_waiter, {});
            }

            stored_promise.set_value();

            if (waiter) {
                waiter.resume();
            }
        }

       private:
        std::mutex stored_mutex;
        bool stored_ready = false;
        std::coroutine_handle<> stored_waiter;
        std::promise<void> stored_promise;
    };

    Future(std::shared_ptr<Signal> signal, Take take) : stored_signal(std::move(signal)), stored_ready(stored_signal->future()), stored_take(take) {}

    static void POLYGLUE_CALL wake(void* signal) noexcept {
        (*static_cast<std::shared_ptr<Signal>*>(signal))->notify();
    }

    static void POLYGLUE_CALL destroy(void* signal) noexcept {
        const std::unique_ptr<std::shared_ptr<Signal>> owned(static_cast<std::shared_ptr<Signal>*>(signal));
    }

    void reset() noexcept {
        if (stored_owned.exchange(false)) {
            polyglue_async_operation_release(operation);
        }

        stored_ready = {};
    }

    void finish(polyglue_status status) {
        reset();

        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

    polyglue_token operation{};
    std::shared_ptr<Signal> stored_signal;
    std::future<void> stored_ready;
    Take stored_take;
    std::atomic<bool> stored_owned = false;
};

}  // namespace polyglue

#endif
