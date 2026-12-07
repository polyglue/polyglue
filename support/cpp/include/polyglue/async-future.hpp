#ifndef POLYGLUE_ASYNC_FUTURE_HPP
#define POLYGLUE_ASYNC_FUTURE_HPP

#include <polyglue/async.h>
#include <polyglue/status-code.hpp>

#include <atomic>
#include <coroutine>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/error-details-abi.hpp>
#include <polyglue/runtime-error.hpp>
#include <type_traits>
#include <utility>

namespace polyglue {

namespace detail {

class AsyncAbi;

}  // namespace detail

// A future is both blocking and awaitable. The completion notification wakes a blocked getter or resumes
// the awaiting coroutine inline on the completing thread, so awaiting creates no thread.
template <typename T>
class Future {
   public:
    using Output = std::conditional_t<std::is_void_v<T>, void, std::optional<T>>;

    Future(Future&& other) noexcept : operation(other.operation), storedSignal(std::move(other.storedSignal)), storedReady(std::move(other.storedReady)), storedTake(other.storedTake), storedOwned(other.storedOwned.exchange(false)) {}

    Future& operator=(Future&& other) noexcept {
        if (this != &other) {
            reset();
            operation = other.operation;
            storedSignal = std::move(other.storedSignal);
            storedReady = std::move(other.storedReady);
            storedTake = other.storedTake;
            storedOwned = other.storedOwned.exchange(false);
        }

        return *this;
    }

    ~Future() { reset(); }

    [[nodiscard]] bool valid() const noexcept { return storedOwned.load(); }

    Status cancel() const noexcept {
        if (!valid()) {
            return Status::InvalidState;
        }

        const auto status = StatusCode::from(polyglue_async_cancel(operation));
        return status == Status::StaleHandle ? Status::InvalidState : status;
    }

    void wait() const {
        if (!valid()) {
            throw RuntimeError(Status::InvalidState);
        }

        storedReady.wait();
    }

    bool await_ready() const {
        if (!valid()) {
            throw RuntimeError(Status::InvalidState);
        }

        return storedSignal->ready();
    }

    bool await_suspend(std::coroutine_handle<> waiter) { return storedSignal->suspend(waiter); }

    T await_resume() { return get(); }

    T get() {
        wait();

        polyglue_error_details* details = nullptr;

        if constexpr (std::is_void_v<T>) {
            const auto status = StatusCode::from(storedTake(operation, nullptr, &details));
            finish(status, details);
        } else {
            Output result;
            const auto status = StatusCode::from(storedTake(operation, &result, &details));
            finish(status, details);

            if (!result) {
                throw RuntimeError(Status::InvalidDescriptor);
            }

            return std::move(*result);
        }
    }

   private:
    friend class detail::AsyncAbi;

    using Take = polyglue_status (*)(polyglue_token, Output*, polyglue_error_details**) noexcept;

    template <typename Start>
    static Future start(Start&& start, Take take) {
        auto signal = std::make_shared<Signal>();
        auto watched = std::make_unique<std::shared_ptr<Signal>>(signal);
        Future future(signal, take);
        const auto started = StatusCode::from(start(&future.operation));

        if (started != Status::Ok) {
            throw RuntimeError(started);
        }

        future.storedOwned = true;
        polyglue_notification watch{watched.release(), wake, destroy};
        const auto registered = StatusCode::from(polyglue_async_watch(future.operation, &watch));

        if (registered != Status::Ok) {
            watched.reset(static_cast<std::shared_ptr<Signal>*>(watch.data));

            if (registered != Status::ClosedContext) {
                throw RuntimeError(registered);
            }

            signal->notify();
        }

        return future;
    }

    class Signal {
       public:
        std::future<void> future() { return storedPromise.get_future(); }

        bool ready() {
            const std::lock_guard lock(storedMutex);
            return storedReady;
        }

        // Suspension is refused when completion already happened, so the coroutine continues without a race.
        bool suspend(std::coroutine_handle<> waiter) {
            const std::lock_guard lock(storedMutex);

            if (storedReady) {
                return false;
            }

            storedWaiter = waiter;
            return true;
        }

        void notify() noexcept {
            std::coroutine_handle<> waiter;

            {
                const std::lock_guard lock(storedMutex);
                storedReady = true;
                waiter = std::exchange(storedWaiter, {});
            }

            storedPromise.set_value();

            if (waiter) {
                waiter.resume();
            }
        }

       private:
        std::mutex storedMutex;
        bool storedReady = false;
        std::coroutine_handle<> storedWaiter;
        std::promise<void> storedPromise;
    };

    Future(std::shared_ptr<Signal> signal, Take take) : storedSignal(std::move(signal)), storedReady(storedSignal->future()), storedTake(take) {}

    static void POLYGLUE_CALL wake(void* signal) noexcept {
        (*static_cast<std::shared_ptr<Signal>*>(signal))->notify();
    }

    static void POLYGLUE_CALL destroy(void* signal) noexcept {
        const std::unique_ptr<std::shared_ptr<Signal>> owned(static_cast<std::shared_ptr<Signal>*>(signal));
    }

    void reset() noexcept {
        if (storedOwned.exchange(false)) {
            StatusCode::from(polyglue_async_operation_release(operation));
        }

        storedReady = {};
    }

    // A failed operation throws the details its provider published, which name the operation, its phase and a safe message.
    void finish(Status status, polyglue_error_details* details) {
        auto adopted = detail::ErrorDetailsAbi::adopt(details);
        reset();

        if (status != Status::Ok) {
            throw RuntimeError(status, std::move(adopted));
        }
    }

    polyglue_token operation{};
    std::shared_ptr<Signal> storedSignal;
    std::future<void> storedReady;
    Take storedTake;
    std::atomic<bool> storedOwned = false;
};

}  // namespace polyglue

#endif
