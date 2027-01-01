#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <telemetry/Sensor.hpp>
#include <telemetry/Ticker.hpp>
#include <telemetry/Unit.hpp>
#include <thread>
#include <utility>
#include <vector>

#include "readings-c.h"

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

    int64_t sum(int64_t limit, telemetry::Ticker ticker) override {
        auto ticks = ticker(limit).subscribe();
        int64_t summed = 0;

        while (const auto tick = ticks.next()) {
            summed += *tick;
        }

        return summed;
    }

    Units broken() override {
        auto [producer, source] = Units::create();
        CHECK(producer.fail(polyglue::Status::ProviderFailed, "the sensor is gone") == polyglue::Status::Ok);
        return std::move(source);
    }

   private:
    std::vector<std::thread> workers;
};

}  // namespace telemetry::check

using telemetry::check::producerCancelled;
using telemetry::check::Sensor;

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

        // A C++ lambda returns a stream through the callback bridge, and the provider reads every tick while a ticker thread sends them.
        std::vector<std::thread> tickers;
        // clang-format off
        const auto summed = client->sum(4, [&tickers](int64_t limit) {
            auto [producer, source] = telemetry::check::Ticks::create();

            tickers.emplace_back([limit, producer = std::move(producer)]() mutable {
                for (int64_t tick = 1; tick <= limit; ++tick) {
                    CHECK(producer.send(tick) == polyglue::Status::Ok);
                }

                CHECK(producer.end() == polyglue::Status::Ok);
            });
            return std::move(source);
        });
        // clang-format on

        for (auto& ticker : tickers) {
            ticker.join();
        }

        CHECK(summed == 10);

        auto failed = client->broken().subscribe();

        try {
            (void)failed.next();
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::ProviderFailed && std::string(error.what()) == "the sensor is gone" && error.details().phase() == "provider");
        }

        CHECK(check_c_broken() == 0);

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

    // A sensor in C streams units, and its stream refuses an undeclared enum value.
    CHECK(check_c_unit_offer() == 0);

    // A C reader takes what has arrived and watches for the rest while a sensor thread sends the readings.
    CHECK(check_c_readings_start() == 0);

    while (check_c_readings_result() < 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    CHECK(check_c_readings_result() == 0);

    polyglue::ServiceRegistry::clear<telemetry::Sensor>();
    CHECK(producerCancelled);
    std::puts("Streams passed");
}
