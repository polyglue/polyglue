#include <async-example/Message.hpp>
#include <async-example/Messages.hpp>
#include <async-example/Reading.hpp>
#include <async-example/Sensor.hpp>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/service-registry.hpp>
#include <polyglue/task.hpp>
#include <string>
#include <thread>
#include <utility>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using app::async_example::Message;
using app::async_example::Messages;
using app::async_example::Reading;
using app::async_example::Sensor;
using polyglue::Completion;
using polyglue::RuntimeError;
using polyglue::Status;

namespace app::async_example::check {

// The inner service keeps each request until the check answers it, as a slow HTTP client does.
class SlowMessages final : public Messages {
   public:
    void echo(Message input, Completion<Message> completion) override { (void)completion.complete(input); }

    void text(std::string, Completion<std::string> completion) override {
        const std::lock_guard lock(storedMutex);
        storedPending.emplace(std::move(completion));
    }

    Completion<std::string> take() {
        const std::lock_guard lock(storedMutex);
        CHECK(storedPending);
        auto taken = std::move(*storedPending);
        storedPending.reset();
        return taken;
    }

   private:
    std::mutex storedMutex;
    std::optional<Completion<std::string>> storedPending;
};

// The outer service awaits the inner one in a task. Cancelling the outer operation cancels the inner one, which resumes the task.
class RelaySensor final : public Sensor {
   public:
    void calibrate(Reading, std::int16_t, Completion<Reading> completion) override { storedHeld.emplace(std::move(completion)); }

    void reset(Completion<void> completion) override { relay().start(std::move(completion)); }

    std::uint32_t count() override { return storedCancelled; }

    std::optional<Completion<Reading>> storedHeld;

   private:
    polyglue::Task<> relay() {
        try {
            (void)co_await polyglue::ServiceRegistry::get<Messages>()->text("slow");
        } catch (const RuntimeError& error) {
            CHECK(error.status() == Status::Cancelled);
            ++storedCancelled;
            throw;
        }
    }

    std::atomic<std::uint32_t> storedCancelled = 0;
};

class CancelChecks {
   public:
    static void verifyStopRunsOnceOnTheCancellingThread(Sensor& sensor, RelaySensor& provider) {
        auto operation = sensor.calibrate({1, 2}, 3);
        auto stops = std::make_shared<int>(0);
        std::thread::id stopped;
        // clang-format off
        const auto stop = [stops, &stopped] { ++*stops; stopped = std::this_thread::get_id(); };
        // clang-format on

        CHECK(provider.storedHeld->onCancel({}) == Status::InvalidArgument);
        CHECK(provider.storedHeld->onCancel(stop) == Status::Ok);
        CHECK(provider.storedHeld->onCancel(stop) == Status::InvalidState);
        CHECK(*stops == 0);

        // clang-format off
        std::thread canceller([&operation] { CHECK(operation.cancel() == Status::Ok && operation.cancel() == Status::Ok); });
        // clang-format on
        const auto cancellerId = canceller.get_id();
        canceller.join();
        CHECK(*stops == 1 && stopped == cancellerId);

        CHECK(provider.storedHeld->onCancel(stop) == Status::Ok);
        CHECK(*stops == 2 && stopped == std::this_thread::get_id());

        const auto moved = std::move(*provider.storedHeld);
        CHECK(provider.storedHeld->onCancel(stop) == Status::InvalidState);
        provider.storedHeld.reset();
    }

    static void verifyAnEndedOperationDropsItsStop(Sensor& sensor, RelaySensor& provider) {
        auto operation = sensor.calibrate({1, 2}, 3);
        auto stops = std::make_shared<int>(0);
        // clang-format off
        CHECK(provider.storedHeld->onCancel([stops] { ++*stops; }) == Status::Ok);
        // clang-format on
        CHECK(stops.use_count() == 2);
        CHECK(provider.storedHeld->complete({4, 5}) == Status::Ok);
        provider.storedHeld.reset();
        CHECK(stops.use_count() == 1);
        CHECK(operation.cancel() == Status::Ok && *stops == 0);
    }

    // The stop resumes the coroutine inline, which destroys the completion while its stop still runs.
    static void verifyCancellingReachesTheInnerOperation(Sensor& sensor, SlowMessages& messages) {
        auto outer = sensor.reset();
        const auto inner = messages.take();
        CHECK(!inner.cancelled());
        CHECK(outer.cancel() == Status::Ok);
        CHECK(inner.cancelled() && sensor.count() == 1);
    }

    static void verifyCancellingRacesWithTheInnerResult(Sensor& sensor, SlowMessages& messages) {
        for (int round = 0; round < 2000; ++round) {
            auto outer = sensor.reset();
            std::atomic<bool> go = false;
            // clang-format off
            std::thread answer([&go, inner = messages.take()] {
                while (!go) {}
                (void)inner.complete(std::string("done"));
            });
            // clang-format on
            go = true;
            CHECK(outer.cancel() == Status::Ok);
            answer.join();
        }
    }

    // A task that waits keeps C++ attached, and nothing of it is left once its caller cancelled and the inner service let go.
    static void verifyClosingWaitsForTheTask(Sensor& sensor, RelaySensor& provider, SlowMessages& messages) {
        auto outer = sensor.reset();
        std::optional<Completion<std::string>> inner(messages.take());
        const auto cancelled = provider.count();
        CHECK(close() == Status::DrainPending);
        CHECK(outer.cancel() == Status::Ok && inner->cancelled() && provider.count() == cancelled + 1);
        inner.reset();
        CHECK(close() == Status::Ok);
    }

   private:
    static Status close() {
        try {
            polyglue::ServiceRegistry::close(std::chrono::milliseconds(0));
        } catch (const RuntimeError& error) {
            return error.status();
        }

        return Status::Ok;
    }
};

}  // namespace app::async_example::check

using app::async_example::check::CancelChecks;
using app::async_example::check::RelaySensor;
using app::async_example::check::SlowMessages;

int main() {
    const auto messages = std::make_shared<SlowMessages>();
    const auto provider = std::make_shared<RelaySensor>();
    polyglue::ServiceRegistry::set<Messages>(messages);
    polyglue::ServiceRegistry::set<Sensor>(provider);
    auto sensor = polyglue::ServiceRegistry::get<Sensor>();

    CancelChecks::verifyStopRunsOnceOnTheCancellingThread(*sensor, *provider);
    CancelChecks::verifyAnEndedOperationDropsItsStop(*sensor, *provider);
    CancelChecks::verifyCancellingReachesTheInnerOperation(*sensor, *messages);
    CancelChecks::verifyCancellingRacesWithTheInnerResult(*sensor, *messages);

    CancelChecks::verifyClosingWaitsForTheTask(*sensor, *provider, *messages);
    std::puts("Cancellation passed");
}
