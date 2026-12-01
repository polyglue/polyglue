#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

#include "polyglue-native.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace telemetry::check {

std::atomic<bool> producerCancelled{false};

using Readings = decltype(std::declval<telemetry::Sensor&>().readings(0));
using Ticks = decltype(std::declval<telemetry::Sensor&>().ticks());
using Units = decltype(std::declval<telemetry::Sensor&>().broken());

class Sensor final : public telemetry::Sensor {
   public:
    explicit Sensor(polyglue_token context) : storedContext(context) {}

    ~Sensor() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    Readings readings(int32_t count) override {
        auto [producer, source] = Readings::create(storedContext, 2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                const auto status = producer.send({static_cast<uint32_t>(index), index * 0.5, telemetry::Unit::Celsius, index % 2 == 0});

                if (status != polyglue::Status::Ok) {
                    producerCancelled = status == polyglue::Status::Cancelled;
                    return;
                }
            }

            CHECK(producer.end() == polyglue::Status::Ok);
        });

        return std::move(source);
    }

    Ticks ticks() override {
        auto [producer, source] = Ticks::create(storedContext);
        CHECK(producer.end() == polyglue::Status::Ok);
        return std::move(source);
    }

    Units broken() override {
        auto [producer, source] = Units::create(storedContext);
        CHECK(producer.end(polyglue::Status::ProviderFailed) == polyglue::Status::Ok);
        return std::move(source);
    }

   private:
    polyglue_token storedContext;
    std::vector<std::thread> workers;
};

}  // namespace telemetry::check

using telemetry::check::Sensor;
using telemetry::check::producerCancelled;

int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::make_unique<Sensor>(context);
    std::unique_ptr<telemetry::Sensor> provider = std::move(implementation);
    CHECK(telemetry::Sensor::bind(context, provider, &owner) == POLYGLUE_OK);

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
            CHECK(error.status() == polyglue::Status::ProviderFailed);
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
            CHECK(error.status() == polyglue::Status::InvalidState);
        }

        unused.request(1);
        CHECK(unused.next().has_value() && !unused.next().has_value());
    }

    polyglue_token producer{};
    polyglue_token source{};
    CHECK(polyglue_stream_create(context, 1, &producer, &source) == POLYGLUE_OK);
    CHECK(polyglue_telemetry_stream_enum_unit_offer(producer, 9) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_stream_release(producer) == POLYGLUE_OK && polyglue_stream_release(source) == POLYGLUE_OK);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(producerCancelled);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("Streams passed");
}
