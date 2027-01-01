#ifndef SUBSCRIPTIONS_CPP_BATTERY_SUBSCRIPTION_HPP
#define SUBSCRIPTIONS_CPP_BATTERY_SUBSCRIPTION_HPP

#include <cstdint>
#include <mutex>
#include <optional>
#include <subscriptions/BatteryListener.hpp>
#include <subscriptions/BatterySubscription.hpp>
#include <utility>

namespace app::subscriptions {

// Owns the retained listener of one subscription until it is cancelled or its monitor closes.
class CppBatterySubscription final : public BatterySubscription {
   public:
    explicit CppBatterySubscription(BatteryListener listener) : storedListener(std::move(listener)) {}

    void cancel() override {
        BatteryListener released;

        {
            const std::lock_guard lock(storedMutex);
            released = std::exchange(storedListener, {});
        }
    }

    bool active() override {
        const std::lock_guard lock(storedMutex);
        return static_cast<bool>(storedListener);
    }

    // Returns the listener to call while the subscription is active, so the monitor calls it outside every lock.
    std::optional<BatteryListener> listener() {
        const std::lock_guard lock(storedMutex);

        if (!storedListener) {
            return std::nullopt;
        }

        return storedListener;
    }

   private:
    std::mutex storedMutex;
    BatteryListener storedListener;
};

}  // namespace app::subscriptions

#endif
