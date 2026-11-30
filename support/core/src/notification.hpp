#ifndef POLYGLUE_NOTIFICATION_HPP
#define POLYGLUE_NOTIFICATION_HPP

#include <polyglue/notification.h>

#include <utility>

namespace polyglue {

class Notification {
   public:
    Notification() = default;
    Notification(const Notification&) = delete;
    Notification& operator=(const Notification&) = delete;

    ~Notification() {
        reset();
    }

    void accept(polyglue_notification& notification) noexcept {
        value_ = std::exchange(notification, {});
    }

    void swap(Notification& other) noexcept {
        std::swap(value_, other.value_);
    }

    bool armed() const noexcept { return value_.notify != nullptr; }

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
    polyglue_notification value_{};
};

}  // namespace polyglue

#endif
