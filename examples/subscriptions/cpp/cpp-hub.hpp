#ifndef SUBSCRIPTIONS_CPP_HUB_HPP
#define SUBSCRIPTIONS_CPP_HUB_HPP

#include <polyglue-native.hpp>

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace app::subscriptions {

// The listener C++ puts in the subscriptions it hands to an echo.
class CppListener final : public Listener {
   public:
    void heard(std::string topic) override {
        storedTopic = std::move(topic);
    }

    std::string storedTopic;
};

class CppHub final : public Hub {
   public:
    // Keeps the listener of the subscription and the optional fallback, and returns how many listeners the hub holds.
    int32_t subscribe(Subscription subscription, std::optional<std::shared_ptr<Listener>> fallback) override {
        storedListeners.push_back(std::move(subscription.listener));

        if (fallback) {
            storedListeners.push_back(std::move(*fallback));
        }

        return static_cast<int32_t>(storedListeners.size());
    }

    int32_t publish(std::string topic) override {
        for (const auto& listener : storedListeners) {
            listener->heard(topic);
        }

        return static_cast<int32_t>(storedListeners.size());
    }

    std::optional<std::shared_ptr<Listener>> latest() override {
        if (storedListeners.empty()) {
            return std::nullopt;
        }

        return storedListeners.back();
    }

    // Hands the echo a subscription with a C++ listener and returns the subscription the echo gives back.
    Subscription echo(std::shared_ptr<Echo> echo, std::string topic) override {
        return echo->bounce(Subscription{std::move(topic), std::make_shared<CppListener>()});
    }

   private:
    std::vector<std::shared_ptr<Listener>> storedListeners;
};

}  // namespace app::subscriptions

#endif
