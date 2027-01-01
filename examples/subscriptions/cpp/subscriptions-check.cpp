#include <atomic>
#include <cstdlib>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <string>
#include <subscriptions/BatteryMonitor.hpp>
#include <subscriptions/BatterySubscription.hpp>
#include <subscriptions/LevelAuditor.hpp>
#include <subscriptions/LevelCheck.hpp>
#include <subscriptions/LevelFeed.hpp>
#include <subscriptions/LevelListener.hpp>
#include <subscriptions/LevelMark.hpp>
#include <subscriptions/LevelMeter.hpp>
#include <subscriptions/LevelRule.hpp>
#include <subscriptions/LevelSubscription.hpp>
#include <subscriptions/LevelUnit.hpp>
#include <subscriptions/Neighbor.hpp>
#include <subscriptions/NewsFeed.hpp>
#include <subscriptions/Reader.hpp>
#include <subscriptions/Subscription.hpp>
#include <thread>
#include <utility>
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

// Keeps every level it receives. A held listener answers only when the check lets it, and a refusing one fails.
class HeldListener final : public LevelListener {
   public:
    void receive(int32_t level, polyglue::Completion<void> completion) override {
        storedLevels.push_back(level);

        if (storedRefuses) {
            (void)completion.fail(polyglue::Status::ProviderFailed, "The listener is full");
        } else if (storedHolds) {
            storedAnswer.emplace(std::move(completion));
        } else {
            (void)completion.complete();
        }
    }

    void answer() {
        auto completion = std::exchange(storedAnswer, std::nullopt);
        (void)completion->complete();
    }

    std::vector<int32_t> storedLevels;
    std::optional<polyglue::Completion<void>> storedAnswer;
    bool storedHolds = false;
    bool storedRefuses = false;
};

// Answers at once and counts nothing, so any thread can call it.
class ReadyListener final : public LevelListener {
   public:
    void receive(int32_t, polyglue::Completion<void> completion) override { (void)completion.complete(); }
};

class ReturningNeighbor final : public Neighbor {
   public:
    Subscription borrow(Subscription subscription) override {
        subscription.reader->read("borrowed");
        return subscription;
    }
};

// Finds a check right when it accepts the first level and refuses the second.
class LimitAuditor final : public LevelAuditor {
   public:
    void audit(LevelCheck check, polyglue::Completion<bool> completion) override { (void)completion.complete(check(1).get() && !check(2).get()); }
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

    static polyglue::Status failure(const std::function<void()>& call) {
        try {
            call();
        } catch (const polyglue::RuntimeError& error) {
            return error.status();
        }

        return polyglue::Status::Ok;
    }

    // Each level waits until every listener answered the one before, so a slow listener loses nothing and sees every level in order.
    static void deliverInOrder() {
        const auto feed = LevelFeed::create(2);
        const auto slow = std::make_shared<HeldListener>();
        const auto quick = std::make_shared<HeldListener>();
        slow->storedHolds = true;
        feed->setListener(slow).get();
        const auto subscription = feed->subscribe(quick).get();

        auto first = feed->publish(10);
        auto second = feed->publish(20);
        auto third = feed->publish(30);
        require(slow->storedLevels == std::vector<int32_t>{10} && quick->storedLevels.empty());

        // Two levels wait already, so a fourth one is refused instead of being lost later.
        require(failure([&] { feed->publish(40).get(); }) == polyglue::Status::ResourceExhausted);

        slow->answer();
        require(first.get() == 2 && slow->storedLevels == std::vector<int32_t>{10, 20});
        slow->answer();
        slow->answer();
        require(second.get() == 2 && third.get() == 2);
        require(slow->storedLevels == std::vector<int32_t>{10, 20, 30} && quick->storedLevels == slow->storedLevels);
        require(subscription->active());
    }

    // A replaced listener finishes the level it has and receives no other, and a cancelled subscription is skipped even while a level is on its way.
    static void replaceAndCancelDuringDelivery() {
        const auto feed = LevelFeed::create(4);
        const auto old = std::make_shared<HeldListener>();
        const auto next = std::make_shared<HeldListener>();
        const auto other = std::make_shared<HeldListener>();
        old->storedHolds = true;
        feed->setListener(old).get();
        const auto subscription = feed->subscribe(other).get();

        auto first = feed->publish(1);
        auto second = feed->publish(2);
        feed->setListener(next).get();
        subscription->cancel().get();
        subscription->cancel().get();
        require(!subscription->active() && next->storedLevels.empty());

        old->answer();
        require(first.get() == 1 && second.get() == 1);
        require(old->storedLevels == std::vector<int32_t>{1} && next->storedLevels == std::vector<int32_t>{2} && other->storedLevels.empty());

        feed->setListener(std::nullopt).get();
        feed->setListener(std::nullopt).get();
        require(feed->publish(3).get() == 0);
    }

    // The slot always holds a listener while another thread replaces it, so every level reaches exactly one.
    static void replaceOnAnotherThread() {
        const auto feed = LevelFeed::create(1);
        const auto one = std::make_shared<ReadyListener>();
        const auto two = std::make_shared<ReadyListener>();
        std::atomic<bool> finished = false;
        feed->setListener(one).get();

        std::thread replacing([&] {
            while (!finished) {
                feed->setListener(two).get();
                feed->setListener(one).get();
            }
        });

        bool delivered = true;

        for (int32_t level = 0; level < 20000; ++level) {
            delivered = feed->publish(level).get() == 1 && delivered;
        }

        finished = true;
        replacing.join();
        require(delivered);
    }

    // One listener that fails does not take the level from the others, and the publisher hears about it.
    static void reportFailure() {
        const auto feed = LevelFeed::create(1);
        const auto refusing = std::make_shared<HeldListener>();
        const auto quick = std::make_shared<HeldListener>();
        refusing->storedRefuses = true;
        const auto one = feed->subscribe(refusing).get();
        const auto two = feed->subscribe(quick).get();
        require(failure([&] { feed->publish(7).get(); }) == polyglue::Status::ProviderFailed);
        require(quick->storedLevels == std::vector<int32_t>{7});
        refusing->storedRefuses = false;
        require(feed->publish(8).get() == 2);
    }

    // Closing ends the subscriptions and fails the levels that wait, while the level on its way still finishes.
    static void closeDuringDelivery() {
        const auto feed = LevelFeed::create(4);
        const auto slow = std::make_shared<HeldListener>();
        slow->storedHolds = true;
        const auto subscription = feed->subscribe(slow).get();
        auto first = feed->publish(1);
        auto second = feed->publish(2);
        feed->close().get();
        require(!subscription->active());
        require(failure([&] { second.get(); }) == polyglue::Status::Cancelled);
        slow->answer();
        require(first.get() == 1 && slow->storedLevels == std::vector<int32_t>{1});
        require(feed->publish(3).get() == 0);
    }

    // The names of an interface hold plain values at compile time, and two of them may share a member name.
    static void readConstants() {
        static_assert(LevelUnit::PERCENT == "%" && LevelUnit::MILLI_VOLT == "mV \"raw\"");
        static_assert(LevelMark::UNKNOWN == -1 && LevelMark::PERCENT == -100 && LevelMark::LOWEST == INT64_MIN && LevelMark::STEP == 0.1F && LevelMark::STRICT);
        static_assert(LevelAuditor::FIRST_LEVEL == 1 && LevelMeter::LAST_LEVEL == 100);
    }

    // The meter asks about a level only after the answer to the one before it, and a slow answer holds no thread of the meter.
    static void measureInOrder() {
        const auto meter = LevelMeter::create();
        std::vector<int32_t> asked;
        std::vector<polyglue::Completion<bool>> waiting;
        // clang-format off
        auto measured = meter->measure(3, [&](int32_t level, polyglue::Completion<bool> completion) {
            asked.push_back(level);
            waiting.push_back(std::move(completion));
        });
        // clang-format on

        for (int32_t level = 1; level <= 3; ++level) {
            require(asked.size() == static_cast<std::size_t>(level) && asked.back() == level);
            const auto answer = std::move(waiting.back());
            waiting.pop_back();
            require(answer.complete(level < 3) == polyglue::Status::Ok);
        }

        require(measured.get() == 2);
    }

    // Every place that holds a check asks it, and a returned one belongs to its caller.
    static void askEveryCheck() {
        const auto meter = LevelMeter::create();
        const auto safe = [](int32_t, polyglue::Completion<bool> completion) { (void)completion.complete(true); };
        const auto unsafe = [](int32_t, polyglue::Completion<bool> completion) { (void)completion.complete(false); };
        meter->begin(1, safe);
        require(meter->outcome().get());
        meter->keep(safe);
        require(meter->recheck(1).get());
        meter->keep(std::nullopt);
        require(!meter->recheck(1).get());
        require(meter->annotate(7, [](int32_t level, std::string unit, polyglue::Completion<std::string> completion) { (void)completion.complete(std::to_string(level) + unit); }).get() == "7%");

        const auto limit = meter->limit(2);
        require(limit(2).get() && !limit(3).get());
        require(meter->measure(5, limit).get() == 2);
        require(meter->apply(LevelRule{"backup", unsafe, safe}).get() && !meter->apply(LevelRule{"strict", unsafe, std::nullopt}).get());
        require(meter->tally({safe, unsafe, limit}).get() == 2);
        // clang-format off
        require(meter->exchange([](std::shared_ptr<LevelAuditor> auditor, LevelCheck check, polyglue::Completion<LevelCheck> completion) {
            const auto first = auditor->audit(check).get();
            (void)completion.complete(LevelCheck([first](int32_t level, polyglue::Completion<bool> answer) { (void)answer.complete(first && level == 2); }));
        }).get());
        // clang-format on
        require(meter->inspect(std::make_shared<LimitAuditor>(), 1).get());
        require(failure([&] { meter->measure(1, [](int32_t, polyglue::Completion<bool> completion) { (void)completion.fail(polyglue::Status::ProviderFailed, "The sensor is offline"); }).get(); }) == polyglue::Status::ProviderFailed);
    }
};

}  // namespace app::subscriptions::check

int main() {
    app::subscriptions::check::SubscriptionsCheck::subscribeAndPublish();
    app::subscriptions::check::SubscriptionsCheck::lendSubscription();
    app::subscriptions::check::SubscriptionsCheck::listenAndSubscribe();
    app::subscriptions::check::SubscriptionsCheck::deliverInOrder();
    app::subscriptions::check::SubscriptionsCheck::replaceAndCancelDuringDelivery();
    app::subscriptions::check::SubscriptionsCheck::replaceOnAnotherThread();
    app::subscriptions::check::SubscriptionsCheck::reportFailure();
    app::subscriptions::check::SubscriptionsCheck::closeDuringDelivery();
    app::subscriptions::check::SubscriptionsCheck::readConstants();
    app::subscriptions::check::SubscriptionsCheck::measureInOrder();
    app::subscriptions::check::SubscriptionsCheck::askEveryCheck();
    return 0;
}
