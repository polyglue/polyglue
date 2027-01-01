#ifndef SUBSCRIPTIONS_CPP_BATTERY_MONITOR_HPP
#define SUBSCRIPTIONS_CPP_BATTERY_MONITOR_HPP

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <subscriptions/BatteryListener.hpp>
#include <subscriptions/BatteryMonitor.hpp>
#include <subscriptions/BatterySubscription.hpp>
#include <utility>
#include <vector>

#include "cpp-battery-subscription.hpp"

namespace app::subscriptions {

// Keeps one listener slot and a list of subscriptions, and calls every listener outside its lock.
class CppBatteryMonitor final : public BatteryMonitor {
   public:
    void setListener(std::optional<BatteryListener> listener) override {
        std::optional<BatteryListener> replaced;

        {
            const std::lock_guard lock(storedMutex);
            replaced = std::exchange(storedListener, std::move(listener));
        }
    }

    std::shared_ptr<BatterySubscription> subscribe(BatteryListener listener) override {
        auto subscription = std::make_shared<CppBatterySubscription>(std::move(listener));
        const std::lock_guard lock(storedMutex);
        std::erase_if(storedSubscriptions, [](const auto& item) { return !item->active(); });
        storedSubscriptions.push_back(subscription);
        return subscription;
    }

    int32_t report(int32_t level) override {
        std::vector<BatteryListener> recipients;

        {
            const std::lock_guard lock(storedMutex);

            if (storedListener) {
                recipients.push_back(*storedListener);
            }

            for (const auto& subscription : storedSubscriptions) {
                if (auto listener = subscription->listener()) {
                    recipients.push_back(std::move(*listener));
                }
            }
        }

        for (const auto& recipient : recipients) {
            recipient(level);
        }

        return static_cast<int32_t>(recipients.size());
    }

    void close() override {
        std::optional<BatteryListener> cleared;
        std::vector<std::shared_ptr<CppBatterySubscription>> ended;

        {
            const std::lock_guard lock(storedMutex);
            cleared = std::exchange(storedListener, std::nullopt);
            ended = std::exchange(storedSubscriptions, {});
        }

        for (const auto& subscription : ended) {
            subscription->cancel();
        }
    }

   private:
    std::mutex storedMutex;
    std::optional<BatteryListener> storedListener;
    std::vector<std::shared_ptr<CppBatterySubscription>> storedSubscriptions;
};

}  // namespace app::subscriptions

#endif
