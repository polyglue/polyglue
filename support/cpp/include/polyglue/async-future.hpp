#ifndef POLYGLUE_ASYNC_FUTURE_HPP
#define POLYGLUE_ASYNC_FUTURE_HPP

#include <polyglue/async.h>

#include <atomic>
#include <future>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <type_traits>
#include <utility>

namespace polyglue {

template <typename T>
class Future {
   public:
    using Output = std::conditional_t<std::is_void_v<T>, void, std::optional<T>>;
    using Take = pg_status (*)(pg_token, Output*) noexcept;

    template <typename Start>
    static Future start(Start&& start, Take take) {
        auto signal = std::make_unique<std::promise<void>>();
        Future future(signal->get_future(), take);
        const auto started = start(&future.operation_);

        if (started != PG_OK) {
            throw RuntimeError(started);
        }

        future.owned_ = true;
        pg_notification watch{signal.release(), wake, destroy};
        const auto registered = pg_async_watch(future.operation_, &watch);

        if (registered != PG_OK) {
            signal.reset(static_cast<std::promise<void>*>(watch.data));

            if (registered != PG_CLOSED_CONTEXT) {
                throw RuntimeError(registered);
            }

            signal->set_value();
        }

        return future;
    }

    Future(Future&& other) noexcept : operation_(other.operation_), ready_(std::move(other.ready_)), take_(other.take_), owned_(other.owned_.exchange(false)) {}

    Future& operator=(Future&& other) noexcept {
        if (this != &other) {
            reset();
            operation_ = other.operation_;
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
    Future(std::future<void> ready, Take take) noexcept : ready_(std::move(ready)), take_(take) {}

    static void PG_CALL wake(void* signal) noexcept {
        static_cast<std::promise<void>*>(signal)->set_value();
    }

    static void PG_CALL destroy(void* signal) noexcept {
        const std::unique_ptr<std::promise<void>> owned(static_cast<std::promise<void>*>(signal));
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
    std::future<void> ready_;
    Take take_;
    std::atomic<bool> owned_ = false;
};

}  // namespace polyglue

#endif
