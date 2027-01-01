#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <polyglue/async.hpp>
#include <polyglue/service-registry.hpp>
#include <refuge/Dog.hpp>
#include <refuge/Feeder.hpp>
#include <refuge/NightPump.hpp>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-dog.hpp"

namespace refuge {

// A night pump only C++ makes. Its provider also answers the pumping it inherits from the pump.
class CppNightPump final : public NightPump {
   public:
    CppNightPump() = default;
    CppNightPump(const CppNightPump&) = delete;
    CppNightPump& operator=(const CppNightPump&) = delete;

    ~CppNightPump() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    void pump(int32_t liters, polyglue::Completion<int32_t> completion) override {
        (void)completion.complete(liters * 2);
    }

    void glow(polyglue::Completion<std::string> completion) override {
        (void)completion.complete(std::string("on"));
    }

    int32_t shift() override {
        return 3;
    }

    void pick(std::vector<std::shared_ptr<Dog>> dogs, polyglue::Completion<std::optional<std::shared_ptr<Dog>>> completion) override {
        (void)completion.complete(dogs.empty() ? std::optional<std::shared_ptr<Dog>>() : std::optional<std::shared_ptr<Dog>>(dogs.back()));
    }

    // Starts the Dart adoption during the call and awaits it on a worker thread, because blocking the isolate would stop the Dart feeder.
    void adoption(polyglue::Completion<std::string> completion) override {
        const std::vector<std::shared_ptr<Dog>> dogs{std::make_shared<CppDog>("Rex"), std::make_shared<CppDog>("Bo")};
        auto adopted = polyglue::ServiceRegistry::get<Feeder>()->adopt(dogs);

        workers.emplace_back([adopted = std::move(adopted), completion = std::move(completion)]() mutable {
            const auto dog = adopted.get();
            (void)completion.complete(dog ? (*dog)->name() : std::string("nobody"));
        });
    }

    // Starts the feeding of the Dart feeder Dart passed during the call and awaits it on a worker thread, which keeps the feeder until it ends.
    void feedWith(std::shared_ptr<Feeder> feeder, int32_t grams, polyglue::Completion<int32_t> completion) override {
        auto fed = feeder->feed(grams);

        workers.emplace_back([feeder = std::move(feeder), fed = std::move(fed), completion = std::move(completion)]() mutable {
            (void)completion.complete(fed.get());
        });
    }

   private:
    std::vector<std::thread> workers;
};

}  // namespace refuge
