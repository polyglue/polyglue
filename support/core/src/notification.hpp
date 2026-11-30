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
        stored_value = std::exchange(notification, {});
    }

    void swap(Notification& other) noexcept {
        std::swap(stored_value, other.stored_value);
    }

    bool armed() const noexcept { return stored_value.notify != nullptr; }

    void dispatch() const noexcept {
        if (stored_value.notify != nullptr) {
            stored_value.notify(stored_value.data);
        }
    }

    void reset() noexcept {
        const auto value = std::exchange(stored_value, {});

        if (value.destroy != nullptr) {
            value.destroy(value.data);
        }
    }

   private:
    polyglue_notification stored_value{};
};

}  // namespace polyglue

#endif
