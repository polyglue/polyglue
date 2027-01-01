#pragma once

#include <atomic>
#include <cstdint>
#include <harbor/Captain.hpp>
#include <harbor/Cargo.hpp>
#include <harbor/Crew.hpp>
#include <harbor/Harbor.hpp>
#include <harbor/Pilot.hpp>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-boat.hpp"
#include "outcomes.hpp"

namespace harbor {

// Calls Dart from threads of its own that outlive the harbor, because an isolate that closes or ends never joins them.
class CppHarbor final : public Harbor {
   public:
    using CargoStream = decltype(std::declval<Harbor&>().cargoStream());
    using Waves = decltype(std::declval<Harbor&>().waves());

    static std::int32_t producing() {
        return producers;
    }

    std::string berths(std::shared_ptr<Pilot> pilot) override {
        // clang-format off
        return Outcomes::of([&pilot] { return "berths " + std::to_string(pilot->berths(std::make_shared<CppBoat>()).size()); });
        // clang-format on
    }

    std::string shifts(std::shared_ptr<Pilot> pilot) override {
        // clang-format off
        return Outcomes::of([&pilot] { return "shifts " + std::to_string(pilot->shifts().size()); });
        // clang-format on
    }

    std::vector<Cargo> cargo() override {
        return load();
    }

    void cargoLater(polyglue::Completion<std::vector<Cargo>> completion) override {
        (void)completion.complete(load());
    }

    CargoStream cargoStream() override {
        auto [producer, source] = CargoStream::create(1);

        // clang-format off
        std::thread([producer = std::move(producer)]() mutable {
            (void)producer.send(load());
            (void)producer.end();
        }).detach();
        // clang-format on

        return std::move(source);
    }

    Waves waves() override {
        auto [producer, source] = Waves::create(2);
        ++producers;

        // clang-format off
        std::thread([producer = std::move(producer)]() mutable {
            for (std::int32_t wave = 0; producer.send(wave) == polyglue::Status::Ok; ++wave) {
            }

            --producers;
        }).detach();
        // clang-format on

        return std::move(source);
    }

    void crash(std::shared_ptr<Pilot> pilot) override {
        // clang-format off
        record([pilot = std::move(pilot)] { return "crash " + std::to_string(pilot->crash()); });
        // clang-format on
    }

    void work(std::shared_ptr<Crew> crew, std::int32_t task) override {
        // clang-format off
        record([working = crew->work(task)]() mutable { return "work " + std::to_string(working.get()); });
        // clang-format on
    }

    void readTides(std::shared_ptr<Pilot> pilot, std::int32_t count) override {
        // clang-format off
        record([tides = pilot->tides(), count]() mutable {
            auto subscription = tides.subscribe();
            std::string read = "tides";

            for (std::int32_t index = 0; count < 0 || index < count; ++index) {
                const auto tide = subscription.next();

                if (!tide) {
                    break;
                }

                read += " " + std::to_string(*tide);
            }

            return read;
        });
        // clang-format on
    }

    void dropTides(std::shared_ptr<Pilot> pilot) override {
        // clang-format off
        record([tides = pilot->tides()]() mutable {
            { const auto dropped = std::move(tides); }
            return std::string("dropped");
        });
        // clang-format on
    }

    std::string captain() override {
        // clang-format off
        return Outcomes::of([] { return "captain " + std::to_string(polyglue::ServiceRegistry::get<Captain>()->rank()); });
        // clang-format on
    }

   private:
    // The first weight is negative, so Dart refuses the list after it took over the first boat and before it reads the others.
    static std::vector<Cargo> load() {
        return {Cargo{std::make_shared<CppBoat>(), -1.0}, Cargo{std::make_shared<CppBoat>(), 1.0}, Cargo{std::make_shared<CppBoat>(), 2.0}};
    }

    template <typename Call>
    static void record(Call call) {
        // clang-format off
        std::thread([call = std::move(call)]() mutable { Outcomes::add(Outcomes::of(std::move(call))); }).detach();
        // clang-format on
    }

    static inline std::atomic<std::int32_t> producers{0};
};

}  // namespace harbor
