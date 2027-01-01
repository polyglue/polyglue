#include <async-example/Reading.hpp>
#include <async-example/Sensor.hpp>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <polyglue/service-registry.hpp>
#include <thread>

#include "sensor-inline.h"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using app::async_example::Reading;
using app::async_example::Sensor;
using polyglue::Completion;
using polyglue::RuntimeError;

namespace app::async_example::check {

class SensorProvider final : public Sensor {
   public:
    SensorProvider(std::optional<Completion<Reading>>& pending, Reading& output, std::atomic<bool>& destroyed) : storedPending(pending), storedOutput(output), storedDestroyed(destroyed) {}

    ~SensorProvider() override { storedDestroyed = true; }

    void calibrate(Reading input, int16_t offset, Completion<Reading> completion) override {
        if (offset < 0) {
            throw RuntimeError(polyglue::Status::ProviderFailed);
        }

        CHECK(input.sensor == 1024);
        CHECK(!storedPending);
        const auto adjusted = static_cast<int64_t>(input.value) + offset;

        if (adjusted < INT32_MIN || adjusted > INT32_MAX) {
            CHECK(completion.fail(polyglue::Status::InvalidArgument, "The offset moves the reading out of range") == polyglue::Status::Ok);
            return;
        }

        storedOutput = {input.sensor, static_cast<int32_t>(adjusted)};
        storedPending.emplace(std::move(completion));
        ++storedStarts;
    }

    void reset(Completion<void> completion) override {
        CHECK(completion.complete() == polyglue::Status::Ok);
    }

    uint32_t count() override { return storedStarts; }

   private:
    std::optional<Completion<Reading>>& storedPending;
    Reading& storedOutput;
    std::atomic<bool>& storedDestroyed;
    uint32_t storedStarts = 0;
};

class SensorChecks {
   public:
    static std::thread completeOnWorker(std::optional<Completion<Reading>>& pending, Reading value) {
        CHECK(pending.has_value());
        // clang-format off
        std::thread producer([completion = std::move(*pending), value] {
            CHECK(completion.complete(value) == polyglue::Status::Ok);
        });
        // clang-format on
        pending.reset();
        return producer;
    }

    static void verifyCProvider() {
        CHECK(set_inline_sensor() == 0);
        const auto consumer = polyglue::ServiceRegistry::get<Sensor>();
        auto future = consumer->calibrate(Reading{UINT64_MAX - 1, 800}, 47);
        auto moved = std::move(future);
        CHECK(!future.valid() && moved.valid());
        const auto result = moved.get();
        CHECK(result.sensor == UINT64_MAX - 1 && result.value == 847);
        CHECK(!moved.valid());
        consumer->reset().get();
        CHECK(consumer->count() == 42);
        polyglue::ServiceRegistry::clear<Sensor>();
    }

    static void verifyCppProvider() {
        std::optional<Completion<Reading>> pending;
        Reading output{};
        std::atomic<bool> destroyed{false};
        polyglue::ServiceRegistry::set<Sensor>(std::make_shared<SensorProvider>(pending, output, destroyed));

        auto consumer = polyglue::ServiceRegistry::get<Sensor>();
        consumer->reset().get();
        auto failed = consumer->calibrate({1024, 800}, -1);

        try {
            failed.get();
            CHECK(false);
        } catch (const RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::ProviderFailed);
        }

        auto overflow = consumer->calibrate({1024, INT32_MAX}, 1);

        try {
            overflow.get();
            CHECK(false);
        } catch (const RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
            CHECK(error.details().operation() == "async_example.Sensor.calibrate" && error.details().phase() == "provider");
            CHECK(error.details().message() == "The offset moves the reading out of range");
        }

        // A C caller starts the same operation through the slot with its own tickets.
        CHECK(start_c_calibration() == 0);
        auto worker = completeOnWorker(pending, output);
        worker.join();
        CHECK(take_c_calibration() == 0);

        auto deferred = consumer->calibrate({1024, 850}, 22);
        auto producer = completeOnWorker(pending, output);
        const auto delivered = deferred.get();
        producer.join();
        CHECK(delivered.sensor == 1024 && delivered.value == 872);

        auto cancelled = consumer->calibrate({1024, 900}, 11);
        CHECK(consumer->count() == 3);
        consumer.reset();
        // clang-format off
        std::thread canceller([&cancelled] {
            CHECK(cancelled.cancel() == polyglue::Status::Ok);
        });
        // clang-format on

        try {
            cancelled.get();
            CHECK(false);
        } catch (const RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::Cancelled);
        }

        canceller.join();
        CHECK(pending->cancelled());
        // Clearing the slot keeps the provider alive while its pending completion remains.
        polyglue::ServiceRegistry::clear<Sensor>();
        CHECK(!destroyed);
        CHECK(pending->complete(output) == polyglue::Status::Cancelled);
        pending.reset();
        CHECK(destroyed);
    }
};

}  // namespace app::async_example::check

using app::async_example::check::SensorChecks;

int main() {
    SensorChecks::verifyCProvider();
    SensorChecks::verifyCppProvider();
}
