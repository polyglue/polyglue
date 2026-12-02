#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

#include "telemetry.hpp"

#include <polyglue/service-registry.hpp>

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
    ~Sensor() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    Readings readings(int32_t count) override {
        auto [producer, source] = Readings::create(2);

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
        auto [producer, source] = Ticks::create();
        CHECK(producer.end() == polyglue::Status::Ok);
        return std::move(source);
    }

    Units broken() override {
        auto [producer, source] = Units::create();
        CHECK(producer.end(polyglue::Status::ProviderFailed) == polyglue::Status::Ok);
        return std::move(source);
    }

   private:
    std::vector<std::thread> workers;
};

}  // namespace telemetry::check

using telemetry::check::Sensor;
using telemetry::check::producerCancelled;

int main() {
    polyglue::ServiceRegistry::set<telemetry::Sensor>(std::make_shared<Sensor>());

    {
        const auto client = polyglue::ServiceRegistry::get<telemetry::Sensor>();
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

        // A reader that never calls request still gets every item, because next asks for one when nothing is outstanding.
        auto unrequested = client->readings(2).subscribe();
        CHECK(unrequested.next()->sensor == 0u);
        CHECK(unrequested.next()->sensor == 1u);
        CHECK(!unrequested.next().has_value());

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

    // A C producer offers through the C ABI, which rejects an undeclared enum value.
    polyglue_token context{};
    polyglue_token producer{};
    polyglue_token source{};
    CHECK(polyglue_runtime_context(&context) == POLYGLUE_OK);
    CHECK(polyglue_stream_create(context, 1, &producer, &source) == POLYGLUE_OK);
    CHECK(telemetry_stream_unit_offer(producer, 9) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_stream_release(producer) == POLYGLUE_OK && polyglue_stream_release(source) == POLYGLUE_OK);

    polyglue::ServiceRegistry::clear<telemetry::Sensor>();
    CHECK(producerCancelled);
    std::puts("Streams passed");
}
