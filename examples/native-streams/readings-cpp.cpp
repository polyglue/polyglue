#include "polyglue-native.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace {

std::atomic<bool> producer_cancelled{false};

using Readings = decltype(std::declval<telemetry::Sensor&>().readings(0));
using Ticks = decltype(std::declval<telemetry::Sensor&>().ticks());
using Units = decltype(std::declval<telemetry::Sensor&>().broken());

class Sensor final : public telemetry::Sensor {
   public:
    explicit Sensor(pg_token context) : context_(context) {}

    ~Sensor() override {
        for (auto& worker : workers_) {
            worker.join();
        }
    }

    Readings readings(int32_t count) override {
        auto [producer, source] = polyglue::make_stream<Readings>(context_, 2);

        workers_.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                const auto status = producer.send({static_cast<uint32_t>(index), index * 0.5, telemetry::Unit::Celsius, index % 2 == 0});

                if (status != PG_OK) {
                    producer_cancelled = status == PG_CANCELLED;
                    return;
                }
            }

            CHECK(producer.end() == PG_OK);
        });

        return std::move(source);
    }

    Ticks ticks() override {
        auto [producer, source] = polyglue::make_stream<Ticks>(context_);
        CHECK(producer.end() == PG_OK);
        return std::move(source);
    }

    Units broken() override {
        auto [producer, source] = polyglue::make_stream<Units>(context_);
        CHECK(producer.end(PG_PROVIDER_FAILED) == PG_OK);
        return std::move(source);
    }

   private:
    pg_token context_;
    std::vector<std::thread> workers_;
};

}  // namespace

int main() {
    pg_token context{};
    pg_token owner{};
    CHECK(pg_context_open(&context) == PG_OK);
    auto implementation = std::make_unique<Sensor>(context);
    std::unique_ptr<telemetry::Sensor> provider = std::move(implementation);
    CHECK(telemetry::Sensor::bind(context, provider, &owner) == PG_OK);

    {
        const auto client = telemetry::Sensor::connect(owner);
        auto subscription = client->readings(50).subscribe();
        subscription.request(3);
        int received = 0;

        while (auto reading = subscription.next()) {
            CHECK(reading->sensor == static_cast<uint32_t>(received) && reading->value == received * 0.5 && reading->valid == (received % 2 == 0));
            ++received;

            if (received % 3 == 0) {
                subscription.request(3);
            }
        }

        CHECK(received == 50);

        auto empty = client->ticks().subscribe();
        CHECK(!empty.next().has_value());

        auto failed = client->broken().subscribe();

        try {
            (void)failed.next();
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == PG_PROVIDER_FAILED);
        }

        auto source = client->readings(1000);
        auto second = client->readings(1);
        auto cancelled = source.subscribe();
        cancelled.request(2);
        CHECK(cancelled.next().has_value());
        cancelled.cancel();
        auto unused = second.subscribe();

        try {
            (void)second.subscribe();
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == PG_INVALID_STATE);
        }

        unused.request(1);
        CHECK(unused.next().has_value() && !unused.next().has_value());
    }

    pg_token producer{};
    pg_token source{};
    CHECK(pg_stream_create(context, 1, &producer, &source) == PG_OK);
    CHECK(pg_telemetry_stream_enum_unit_offer(producer, 9) == PG_INVALID_ARGUMENT);
    CHECK(pg_stream_release(producer) == PG_OK && pg_stream_release(source) == PG_OK);

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(producer_cancelled);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    std::puts("Streams passed");
}
