#include <subscriptions.hpp>

#include <cstdlib>
#include <memory>
#include <string>

namespace app::subscriptions::check {

class CountingReader final : public Reader {
   public:
    void read(std::string topic) override {
        storedTopic = std::move(topic);
        ++storedCount;
    }

    std::string storedTopic;
    int storedCount = 0;
};

class ReturningNeighbor final : public Neighbor {
   public:
    Subscription borrow(Subscription subscription) override {
        subscription.reader->read("borrowed");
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

    // A reader travels inside a record and an optional, and the feed keeps and calls both.
    static void subscribeAndPublish() {
        const auto feed = NewsFeed::create();
        const auto reader = std::make_shared<CountingReader>();
        const auto fallback = std::make_shared<CountingReader>();
        require(feed->subscribe(Subscription{"news", reader}, fallback) == 2);
        require(feed->subscribe(Subscription{"sports", reader}, std::nullopt) == 3);
        require(feed->publish("weather") == 3);
        require(reader->storedCount == 2 && fallback->storedCount == 1 && fallback->storedTopic == "weather");

        const auto latest = feed->latest();
        require(latest.has_value() && *latest == reader);
        require(!NewsFeed::create()->latest().has_value());
    }

    // A neighbor borrows a subscription with a C++ reader and gives it back.
    static void lendSubscription() {
        const auto feed = NewsFeed::create();
        const auto returned = feed->lend(std::make_shared<ReturningNeighbor>(), "comics");
        require(returned.topic == "comics");
        returned.reader->read("again");
    }
};

}  // namespace app::subscriptions::check

int main() {
    app::subscriptions::check::SubscriptionsCheck::subscribeAndPublish();
    app::subscriptions::check::SubscriptionsCheck::lendSubscription();
    return 0;
}
