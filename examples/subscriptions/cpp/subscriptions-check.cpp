#include <cstdlib>
#include <memory>
#include <string>
#include <subscriptions.hpp>
#include <vector>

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

    // The slot keeps only the last listener, each subscription is independent and closing the monitor ends them all.
    static void listenAndSubscribe() {
        const auto monitor = BatteryMonitor::create();
        std::vector<int32_t> first;
        std::vector<int32_t> second;
        monitor->setListener([&first](int32_t level) { first.push_back(level); });
        require(monitor->report(10) == 1);
        monitor->setListener([&second](int32_t level) { second.push_back(level); });
        require(monitor->report(20) == 1);
        require(first == std::vector<int32_t>{10} && second == std::vector<int32_t>{20});
        monitor->setListener(std::nullopt);
        monitor->setListener(std::nullopt);
        require(monitor->report(30) == 0);

        std::vector<int32_t> alpha;
        std::vector<int32_t> beta;
        const auto one = monitor->subscribe([&alpha](int32_t level) { alpha.push_back(level); });
        const auto two = monitor->subscribe([&beta](int32_t level) { beta.push_back(level); });
        require(monitor->report(40) == 2);
        one->cancel();
        one->cancel();
        require(!one->active() && two->active());
        require(monitor->report(50) == 1);
        require(alpha == std::vector<int32_t>{40} && beta == std::vector<int32_t>{40, 50});

        monitor->close();
        require(!two->active());
        require(monitor->report(60) == 0);
        require(beta == std::vector<int32_t>{40, 50});
    }
};

}  // namespace app::subscriptions::check

int main() {
    app::subscriptions::check::SubscriptionsCheck::subscribeAndPublish();
    app::subscriptions::check::SubscriptionsCheck::lendSubscription();
    app::subscriptions::check::SubscriptionsCheck::listenAndSubscribe();
    return 0;
}
