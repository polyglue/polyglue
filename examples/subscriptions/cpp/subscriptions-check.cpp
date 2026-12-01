#include <polyglue-native.hpp>

#include <cstdlib>
#include <memory>
#include <string>

namespace app::subscriptions::check {

class CountingListener final : public Listener {
   public:
    void heard(std::string topic) override {
        storedTopic = std::move(topic);
        ++storedCount;
    }

    std::string storedTopic;
    int storedCount = 0;
};

class ReturningEcho final : public Echo {
   public:
    Subscription bounce(Subscription subscription) override {
        subscription.listener->heard("bounced");
        return subscription;
    }
};

class SubscriptionsCheck {
   public:
    static void require(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    // A listener travels inside a record and an optional, and the hub keeps and calls both.
    static void subscribeAndPublish() {
        const auto hub = Hub::create();
        const auto listener = std::make_shared<CountingListener>();
        const auto fallback = std::make_shared<CountingListener>();
        require(hub->subscribe(Subscription{"news", listener}, fallback) == 2);
        require(hub->subscribe(Subscription{"sports", listener}, std::nullopt) == 3);
        require(hub->publish("weather") == 3);
        require(listener->storedCount == 2 && fallback->storedCount == 1 && fallback->storedTopic == "weather");

        const auto latest = hub->latest();
        require(latest.has_value() && *latest == listener);
        require(!Hub::create()->latest().has_value());
    }

    // An echo receives a subscription with a C++ listener and returns it.
    static void echoSubscription() {
        const auto hub = Hub::create();
        const auto echoed = hub->echo(std::make_shared<ReturningEcho>(), "echo");
        require(echoed.topic == "echo");
        echoed.listener->heard("again");
    }
};

}  // namespace app::subscriptions::check

int main() {
    app::subscriptions::check::SubscriptionsCheck::subscribeAndPublish();
    app::subscriptions::check::SubscriptionsCheck::echoSubscription();
    return 0;
}
