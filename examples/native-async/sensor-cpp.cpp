#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <thread>

#include "polyglue-native.hpp"

extern "C" pg_status bind_inline_sensor(pg_token context, pg_token* owner);

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace {

using app::async_example::Reading;
using app::async_example::Sensor;
using polyglue::Completion;
using polyglue::RuntimeError;

class SensorProvider final : public Sensor::Provider {
   public:
    SensorProvider(std::optional<Completion<Reading>>& pending, Reading& output, std::atomic<bool>& destroyed) : pending_(pending), output_(output), destroyed_(destroyed) {}

    ~SensorProvider() override { destroyed_ = true; }

    void calibrate(Reading input, int16_t offset, Completion<Reading> completion) override {
        if (offset < 0) {
            throw RuntimeError(PG_PROVIDER_FAILED);
        }

        CHECK(input.sensor == 1024);
        CHECK(!pending_);
        const auto adjusted = static_cast<int64_t>(input.value) + offset;

        if (adjusted < INT32_MIN || adjusted > INT32_MAX) {
            CHECK(completion.fail(PG_INVALID_ARGUMENT) == PG_OK);
            return;
        }

        output_ = {input.sensor, static_cast<int32_t>(adjusted)};
        pending_.emplace(std::move(completion));
        ++starts_;
    }

    void reset(Completion<void> completion) override {
        CHECK(completion.complete() == PG_OK);
    }

    uint32_t count() override { return starts_; }

   private:
    std::optional<Completion<Reading>>& pending_;
    Reading& output_;
    std::atomic<bool>& destroyed_;
    uint32_t starts_ = 0;
};

std::thread complete_on_worker(std::optional<Completion<Reading>>& pending, Reading value) {
    CHECK(pending.has_value());
    // clang-format off
    std::thread producer([completion = std::move(*pending), value] {
        CHECK(completion.complete(value) == PG_OK);
    });
    // clang-format on
    pending.reset();
    return producer;
}

void verify_c_provider(pg_token context) {
    pg_token owner{};
    CHECK(bind_inline_sensor(context, &owner) == PG_OK);
    const auto consumer = Sensor::connect(context, owner);
    CHECK(pg_provider_release(owner) == PG_OK);
    auto future = consumer->calibrate(Reading{UINT64_MAX - 1, 800}, 47);
    auto moved = std::move(future);
    CHECK(!future.valid() && moved.valid());
    const auto result = moved.get();
    CHECK(result.sensor == UINT64_MAX - 1 && result.value == 847);
    CHECK(!moved.valid());
    consumer->reset().get();
    CHECK(consumer->count() == 42);
}

void verify_close_before_watch() {
    pg_token context{};
    pg_token owner{};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(bind_inline_sensor(context, &owner) == PG_OK);
    // clang-format off
    const auto start = [&](pg_token* operation) {
        CHECK(pg_async_example_call_sensor_reset(context, owner, operation) == PG_OK);
        CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
        return PG_OK;
    };
    const auto take = [](pg_token operation, void*) noexcept {
        return pg_async_example_async_sensor_reset_take(operation);
    };
    // clang-format on
    auto future = polyglue::Future<void>::start(start, take);

    try {
        future.get();
        CHECK(false);
    } catch (const RuntimeError& error) {
        CHECK(error.status() == PG_CANCELLED);
    }

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

void verify_cpp_provider(pg_token context) {
    std::optional<Completion<Reading>> pending;
    Reading output{};
    std::atomic<bool> destroyed{false};
    std::unique_ptr<Sensor::Provider> provider = std::make_unique<SensorProvider>(pending, output, destroyed);
    pg_token owner{};
    CHECK(Sensor::bind(context, provider, &owner) == PG_OK && !provider);

    pg_token other{};
    CHECK(pg_context_open(&other) == PG_OK);

    try {
        Sensor::connect(other, owner);
        CHECK(false);
    } catch (const RuntimeError& error) {
        CHECK(error.status() == PG_INVALID_ORIGIN);
    }

    CHECK(pg_context_close(other) == PG_OK);
    CHECK(pg_context_release(other) == PG_OK);

    auto consumer = Sensor::connect(context, owner);
    consumer->reset().get();
    auto failed = consumer->calibrate({1024, 800}, -1);

    try {
        failed.get();
        CHECK(false);
    } catch (const RuntimeError& error) {
        CHECK(error.status() == PG_PROVIDER_FAILED);
    }

    auto overflow = consumer->calibrate({1024, INT32_MAX}, 1);

    try {
        overflow.get();
        CHECK(false);
    } catch (const RuntimeError& error) {
        CHECK(error.status() == PG_INVALID_ARGUMENT);
    }

    pg_token operation{};
    CHECK(pg_async_example_call_sensor_calibrate(context, owner, {1024, 800}, 10, &operation) == PG_OK);
    auto worker = complete_on_worker(pending, output);
    worker.join();
    pg_async_example_value_reading value{};
    CHECK(pg_async_example_async_sensor_calibrate_take(operation, &value) == PG_OK);
    CHECK(value.sensor == 1024 && value.value == 810);
    CHECK(pg_async_operation_release(operation) == PG_OK);
    CHECK(pg_provider_release(owner) == PG_OK);

    auto deferred = consumer->calibrate({1024, 850}, 22);
    auto producer = complete_on_worker(pending, output);
    const auto delivered = deferred.get();
    producer.join();
    CHECK(delivered.sensor == 1024 && delivered.value == 872);

    auto cancelled = consumer->calibrate({1024, 900}, 11);
    CHECK(consumer->count() == 3);
    consumer.reset();
    // clang-format off
    std::thread canceller([&cancelled] {
        CHECK(cancelled.cancel() == PG_OK);
    });
    // clang-format on

    try {
        cancelled.get();
        CHECK(false);
    } catch (const RuntimeError& error) {
        CHECK(error.status() == PG_CANCELLED);
    }

    canceller.join();
    CHECK(pending->cancelled());
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING && !destroyed);
    CHECK(pending->complete(output) == PG_CANCELLED);
    pending.reset();
    CHECK(destroyed);
}

}  // namespace

int main() {
    verify_close_before_watch();
    pg_token context{};
    CHECK(pg_context_open(&context) == PG_OK);
    verify_c_provider(context);
    verify_cpp_provider(context);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}
