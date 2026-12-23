#ifndef POLYGLUE_NOTIFICATION_HPP
#define POLYGLUE_NOTIFICATION_HPP

#include <polyglue/notification.h>

#include <utility>

namespace polyglue {

class Notification {
   public:
    Notification() = default;
    Notification(Notification&& other) noexcept : storedValue(std::exchange(other.storedValue, {})) {}
    Notification(const Notification&) = delete;
    Notification& operator=(const Notification&) = delete;

    ~Notification() {
        reset();
    }

    void accept(abi::Notification& notification) noexcept {
        storedValue = std::exchange(notification, {});
    }

    void swap(Notification& other) noexcept {
        std::swap(storedValue, other.storedValue);
    }

    bool armed() const noexcept { return storedValue.notify != nullptr; }

    void dispatch() const noexcept {
        if (storedValue.notify != nullptr) {
            storedValue.notify(storedValue.data);
        }
    }

    void reset() noexcept {
        const auto value = std::exchange(storedValue, {});

        if (value.destroy != nullptr) {
            value.destroy(value.data);
        }
    }

   private:
    abi::Notification storedValue{};
};

}  // namespace polyglue

#endif
