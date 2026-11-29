#ifndef POLYGLUE_ASYNC_NOTIFICATION_HPP
#define POLYGLUE_ASYNC_NOTIFICATION_HPP

#include <polyglue/async.h>

#include <utility>

namespace polyglue {

class AsyncNotification {
   public:
    AsyncNotification() = default;
    AsyncNotification(const AsyncNotification&) = delete;
    AsyncNotification& operator=(const AsyncNotification&) = delete;

    ~AsyncNotification() {
        reset();
    }

    void accept(pg_async_notification& notification) noexcept {
        value_ = std::exchange(notification, {});
    }

    void swap(AsyncNotification& other) noexcept {
        std::swap(value_, other.value_);
    }

    void dispatch() const noexcept {
        if (value_.notify != nullptr) {
            value_.notify(value_.data);
        }
    }

    void reset() noexcept {
        const auto value = std::exchange(value_, {});

        if (value.destroy != nullptr) {
            value.destroy(value.data);
        }
    }

   private:
    pg_async_notification value_{};
};

}  // namespace polyglue

#endif
