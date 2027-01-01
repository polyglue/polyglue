#ifndef POLYGLUE_ASYNC_FUTURE_HPP
#define POLYGLUE_ASYNC_FUTURE_HPP

#include <polyglue/bridge.h>

#include <atomic>
#include <coroutine>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/error-details-abi.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <polyglue/type-contract.hpp>
#include <type_traits>
#include <utility>

namespace polyglue {

namespace detail {

class AsyncAbi;

}  // namespace detail

// The result of an async call. A caller waits for it with get, awaits it in a coroutine or watches it, and none of them creates a thread.
template <typename T>
class Future {
   public:
    Future(Future&& other) noexcept : storedOperation(std::exchange(other.storedOperation, {})), storedTaken(other.storedTaken.load()), storedSignal(std::move(other.storedSignal)) {}

    Future& operator=(Future&& other) noexcept {
        if (this != &other) {
            reset();
            storedOperation = std::exchange(other.storedOperation, {});
            storedTaken = other.storedTaken.load();
            storedSignal = std::move(other.storedSignal);
        }

        return *this;
    }

    ~Future() { reset(); }

    [[nodiscard]] bool valid() const noexcept { return storedOperation.ticket != 0 && !storedTaken; }

    // Any thread may cancel, also while another one takes the result.
    Status cancel() const noexcept { return valid() ? static_cast<Status>(polyglue_async_cancel(storedOperation, nullptr)) : Status::InvalidState; }

    // Calls ready once when the result is there, on the thread that completes the call, or at once when it already is. It must not throw.
    void watch(std::function<void()> ready) const {
        if (!signal().watch(ready)) {
            ready();
        }
    }

    void wait() const { signal().wait(); }

    T get() {
        wait();
        abi::AsyncDelivery delivery{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_async_delivery_claim(storedOperation, detail::TypeContract<T>::value, &delivery, runtime.details()));

        const Delivery owned{*this, delivery};
        runtime.require(polyglue_async_delivery_commit(delivery.owner, Status::Ok, runtime.details()));

        if (delivery.status != Status::Ok) {
            throw failure(delivery);
        }

        if constexpr (!std::is_void_v<T>) {
            return std::move(*static_cast<T*>(const_cast<void*>(delivery.data)));
        }
    }

    bool await_ready() const { return signal().ready(); }
    bool await_suspend(std::coroutine_handle<> waiter) const {
        return signal().watch([waiter] { waiter.resume(); });
    }
    T await_resume() { return get(); }

   private:
    friend class detail::AsyncAbi;

    class Signal {
       public:
        bool ready() {
            const std::lock_guard lock(storedMutex);
            return storedReady;
        }

        // Refuses a watch once the result is there, so its caller continues without a race.
        bool watch(std::function<void()> waiter) {
            const std::lock_guard lock(storedMutex);

            if (storedReady) {
                return false;
            }

            storedWaiter = std::move(waiter);
            return true;
        }

        void wait() const { storedDone.wait(); }

        void notify() noexcept {
            std::function<void()> waiter;

            {
                const std::lock_guard lock(storedMutex);
                storedReady = true;
                waiter.swap(storedWaiter);
            }

            storedPromise.set_value();

            if (waiter) {
                waiter();
            }
        }

       private:
        std::mutex storedMutex;
        bool storedReady = false;
        std::function<void()> storedWaiter;
        std::promise<void> storedPromise;
        std::shared_future<void> storedDone = storedPromise.get_future().share();
    };

    // The result stays with the delivery until it moved to the caller, and a future gives it once.
    struct Delivery {
        Future& future;
        const abi::AsyncDelivery& delivery;

        ~Delivery() {
            (void)polyglue_async_delivery_release(delivery.owner, nullptr);
            future.reset();
        }
    };

    // Adopts a started operation. A closing context refuses the watch, and its operation has already ended.
    explicit Future(abi::Token operation) : storedOperation(operation) {
        try {
            storedSignal = std::make_shared<Signal>();
            auto watched = std::make_unique<std::shared_ptr<Signal>>(storedSignal);
            abi::Notification notification{watched.get(), Future::wake, Future::forget};
            detail::RuntimeCall runtime;
            const auto status = polyglue_async_watch(operation, &notification, runtime.details());

            if (status == Status::Ok) {
                (void)watched.release();
            } else if (status == Status::ClosedContext) {
                storedSignal->notify();
            } else {
                runtime.require(status);
            }
        } catch (...) {
            reset();
            throw;
        }
    }

    static void POLYGLUE_CALL wake(void* signal) noexcept { (*static_cast<std::shared_ptr<Signal>*>(signal))->notify(); }
    static void POLYGLUE_CALL forget(void* signal) noexcept { const std::unique_ptr<std::shared_ptr<Signal>> owned(static_cast<std::shared_ptr<Signal>*>(signal)); }

    static RuntimeError failure(const abi::AsyncDelivery& delivery) {
        abi::ErrorDetails* details = nullptr;
        polyglue_error_details_copy(static_cast<const abi::ErrorDetails*>(delivery.data), &details);
        return RuntimeError(static_cast<Status>(delivery.status), detail::ErrorDetailsAbi::adopt(details));
    }

    Signal& signal() const {
        if (!valid()) {
            throw RuntimeError(Status::InvalidState);
        }

        return *storedSignal;
    }

    void reset() noexcept {
        if (storedOperation.ticket != 0 && !storedTaken.exchange(true)) {
            (void)polyglue_async_operation_release(storedOperation, nullptr);
        }
    }

    abi::Token storedOperation{};
    // The operation keeps its value after its result was taken, because another thread can read it to cancel.
    std::atomic<bool> storedTaken = false;
    std::shared_ptr<Signal> storedSignal;
};

}  // namespace polyglue

#endif
