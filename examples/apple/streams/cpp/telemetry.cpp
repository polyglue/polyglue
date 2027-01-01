#include <atomic>
#include <cstdint>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <string_view>
#include <telemetry/Feed.hpp>
#include <telemetry/Locate.hpp>
#include <telemetry/Pager.hpp>
#include <telemetry/Probe.hpp>
#include <telemetry/Reading.hpp>
#include <telemetry/Sensor.hpp>
#include <telemetry/Shot.hpp>
#include <telemetry/Sighting.hpp>
#include <telemetry/Unit.hpp>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-probe.hpp"

namespace app::telemetry::example {

using Readings = decltype(std::declval<app::telemetry::Sensor&>().readings(0));
using Ticks = decltype(std::declval<app::telemetry::Sensor&>().ticks());
using TickProducer = decltype(Ticks::create().first);
using Units = decltype(std::declval<app::telemetry::Sensor&>().broken());
using Probes = decltype(std::declval<app::telemetry::Sensor&>().probes(0));
using Frames = decltype(std::declval<app::telemetry::Sensor&>().frames(0));
using Shots = decltype(std::declval<app::telemetry::Sensor&>().shots(0));

// Produces from worker threads that wait for demand, and reads Swift streams one item at a time.
class CppSensor final : public app::telemetry::Sensor {
   public:
    ~CppSensor() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    Readings readings(int32_t count) override {
        auto [producer, source] = Readings::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                const app::telemetry::Reading reading{static_cast<uint32_t>(index), index * 0.5, index % 2 == 0 ? app::telemetry::Unit::Celsius : app::telemetry::Unit::Fahrenheit, "sensor " + std::to_string(index)};

                if (producer.send(reading) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // Produces until the reader cancels, which a reader that stops early must do.
    Ticks ticks() override {
        auto [producer, source] = Ticks::create(1);

        workers.emplace_back([this, producer = std::move(producer)]() mutable {
            for (int64_t tick = 0;; ++tick) {
                const auto status = producer.send(tick);

                if (status != polyglue::Status::Ok) {
                    cancelled = status == polyglue::Status::Cancelled;
                    return;
                }
            }
        });

        return std::move(source);
    }

    // The sensor keeps the producer of a stream that never sends, so the stream stays open until its reader cancels.
    Ticks silent() override {
        auto [producer, source] = Ticks::create(1);
        quiet.emplace_back(std::move(producer));
        return std::move(source);
    }

    Units broken() override {
        auto [producer, source] = Units::create();
        (void)producer.fail(polyglue::Status::ProviderFailed, "The sensor is gone");
        return std::move(source);
    }

    bool tickerCancelled() override {
        return cancelled;
    }

    int64_t total(std::shared_ptr<app::telemetry::Feed> feed) override {
        auto subscription = feed->numbers(5).subscribe();
        int64_t sum = 0;

        for (;;) {
            subscription.request(1);
            const auto value = subscription.next();

            if (!value) {
                return sum;
            }

            sum += *value;
        }
    }

    std::string joined(std::shared_ptr<app::telemetry::Feed> feed) override {
        auto subscription = feed->labels().subscribe();
        std::string text;

        for (;;) {
            subscription.request(1);
            const auto value = subscription.next();

            if (!value) {
                return text;
            }

            text += *value;
        }
    }

    // A Swift sequence that throws ends its stream with the error's status.
    int32_t failure(std::shared_ptr<app::telemetry::Feed> feed) override {
        auto subscription = feed->failing().subscribe();

        try {
            for (;;) {
                subscription.request(1);

                if (!subscription.next()) {
                    return 0;
                }
            }
        } catch (const polyglue::RuntimeError& error) {
            const auto explained = std::string_view(error.what()) == "The feed failed" && error.details().phase() == "provider";
            return explained ? static_cast<int32_t>(error.status()) : -1;
        }
    }

    // Each item is a reference to a new probe, so the reader holds the C++ object itself.
    Probes probes(int32_t count) override {
        auto [producer, source] = Probes::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                std::shared_ptr<app::telemetry::Probe> probe = std::make_shared<CppProbe>("probe " + std::to_string(index));

                if (producer.send(std::move(probe)) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // Each item owns its own shared bytes, filled with its index.
    Frames frames(int32_t count) override {
        auto [producer, source] = Frames::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                const std::vector<std::uint8_t> bytes(static_cast<std::size_t>(index + 1), static_cast<std::uint8_t>(index));

                if (producer.send(polyglue::DataRef::copy(bytes)) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // Each shot holds a photo the worker releases after sending it.
    Shots shots(int32_t count) override {
        auto [producer, source] = Shots::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                const std::vector<std::uint8_t> bytes{static_cast<std::uint8_t>(index), 9};

                if (producer.send(app::telemetry::Shot{"print " + std::to_string(index), polyglue::DataRef::copy(bytes)}) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // Awaits the stream an async Swift operation returns, then adds its numbers in order.
    std::int64_t awaited() override {
        return paged(polyglue::ServiceRegistry::get<app::telemetry::Pager>(), 4);
    }

    // Awaits the stream of a Swift pager passed as a reference, then adds its numbers in order.
    std::int64_t paged(std::shared_ptr<app::telemetry::Pager> pager, std::int32_t count) override {
        auto subscription = pager->pages(count).get().subscribe();
        std::int64_t total = 0;

        for (;;) {
            subscription.request(1);
            const auto number = subscription.next();

            if (!number) {
                return total;
            }

            total = total * 10 + *number;
        }
    }

    std::shared_ptr<app::telemetry::Pager> forward(std::shared_ptr<app::telemetry::Pager> pager) override {
        return pager;
    }

    void lend(std::shared_ptr<app::telemetry::Pager> pager, polyglue::Completion<std::shared_ptr<app::telemetry::Pager>> completion) override {
        (void)completion.complete(std::move(pager));
    }

    // Leaving the scope releases the subscription, which cancels the stream while the Swift sequence waits.
    std::int64_t abandon(std::shared_ptr<app::telemetry::Feed> feed) override {
        auto subscription = feed->waiting().subscribe();
        subscription.request(2);
        return subscription.next().value_or(-1);
    }

    // The failure of an async Swift operation carries its operation, phase and message to C++.
    std::string refusal(std::shared_ptr<app::telemetry::Pager> pager) override {
        try {
            (void)pager->pages(-1).get();
            return "";
        } catch (const polyglue::RuntimeError& error) {
            const auto details = error.details();
            return std::to_string(static_cast<int32_t>(error.status())) + "|" + std::string(details.operation()) + "|" + std::string(details.phase()) + "|" + error.what();
        }
    }

    app::telemetry::Sighting locate(app::telemetry::Locate finder, std::string name) override {
        auto probe = finder(name);

        if (!probe.lock()) {
            return {app::telemetry::Sighting::Nowhere{}};
        }

        return {app::telemetry::Sighting::Seen{std::move(probe)}};
    }

    // Reads the probes a Swift feed relays and joins their names.
    std::string relayed(std::shared_ptr<app::telemetry::Feed> feed) override {
        auto subscription = feed->relay(3).subscribe();
        std::string names;

        for (;;) {
            subscription.request(1);
            const auto probe = subscription.next();

            if (!probe) {
                return names;
            }

            names += (names.empty() ? "" : ",") + (*probe)->name();
        }
    }

    // Names the labels and bytes of the shots a Swift feed produces.
    std::string shotLabels(std::shared_ptr<app::telemetry::Feed> feed) override {
        auto subscription = feed->shots().subscribe();
        std::string labels;

        for (;;) {
            subscription.request(1);
            const auto shot = subscription.next();

            if (!shot) {
                return labels;
            }

            labels += "[" + shot->label + ":";

            for (const auto byte : shot->photo.bytes()) {
                labels += std::to_string(byte);
            }

            labels += "]";
        }
    }

    // Reads the buffers a Swift feed produces and adds their sizes.
    int64_t sizes(std::shared_ptr<app::telemetry::Feed> feed) override {
        auto subscription = feed->frames().subscribe();
        int64_t total = 0;

        for (;;) {
            subscription.request(1);
            const auto frame = subscription.next();

            if (!frame) {
                return total;
            }

            total += static_cast<int64_t>(frame->size());
        }
    }

   private:
    std::vector<std::thread> workers;
    std::vector<TickProducer> quiet;
    std::atomic<bool> cancelled{false};
};

}  // namespace app::telemetry::example

namespace app::telemetry {

std::shared_ptr<Sensor> Sensor::create() {
    return std::make_shared<example::CppSensor>();
}

}  // namespace app::telemetry
