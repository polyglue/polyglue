#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <thread>

#include "polyglue-native.hpp"

#include <polyglue/service-registry.hpp>

extern "C" polyglue_status bind_inline_sensor(polyglue_token context, polyglue_token* owner);
extern "C" polyglue_status set_inline_sensor(void);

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

class SensorProvider final : public Sensor::Provider {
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
            CHECK(completion.fail(polyglue::Status::InvalidArgument) == polyglue::Status::Ok);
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
        CHECK(set_inline_sensor() == POLYGLUE_OK);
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

    // Only a C caller owns an explicit context, so this check drives the C++ future from a C ticket the way generated glue does.
    static void verifyCloseBeforeWatch() {
        polyglue_token context{};
        polyglue_token owner{};
        CHECK(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
        CHECK(bind_inline_sensor(context, &owner) == POLYGLUE_OK);
        // clang-format off
        const auto start = [&](polyglue_token* operation) {
            CHECK(polyglue_async_example_call_sensor_reset(context, owner, operation) == POLYGLUE_OK);
            CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
            return POLYGLUE_OK;
        };
        const auto take = [](polyglue_token operation, void*) noexcept {
            return polyglue_async_example_async_sensor_reset_take(operation);
        };
        // clang-format on
        auto future = polyglue::detail::AsyncAbi::start<void>(start, take);

        try {
            future.get();
            CHECK(false);
        } catch (const RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::Cancelled);
        }

        CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
        CHECK(polyglue_context_release(context) == POLYGLUE_OK);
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
        }

        // A C caller starts the same operation through the slot with its own tickets.
        polyglue_token context{};
        polyglue_token owner{};
        polyglue_token operation{};
        CHECK(polyglue_runtime_context(&context) == POLYGLUE_OK);
        CHECK(polyglue_service_get(polyglue_async_example_interface_sensor_service_key(), &owner) == POLYGLUE_OK);
        CHECK(polyglue_async_example_call_sensor_calibrate(context, owner, {1024, 800}, 10, &operation) == POLYGLUE_OK);
        auto worker = completeOnWorker(pending, output);
        worker.join();
        polyglue_async_example_value_reading value{};
        CHECK(polyglue_async_example_async_sensor_calibrate_take(operation, &value) == POLYGLUE_OK);
        CHECK(value.sensor == 1024 && value.value == 810);
        CHECK(polyglue_async_operation_release(operation) == POLYGLUE_OK);
        CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);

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
    SensorChecks::verifyCloseBeforeWatch();
    SensorChecks::verifyCProvider();
    SensorChecks::verifyCppProvider();
}
