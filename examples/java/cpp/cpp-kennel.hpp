#ifndef POLYGLUE_EXAMPLE_CPP_KENNEL_HPP
#define POLYGLUE_EXAMPLE_CPP_KENNEL_HPP

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "ledger.hpp"

namespace app::ledger {

// Produces walks and names from worker threads that wait for demand, and ends the closures stream with a failure.
class CppKennel final : public Kennel {
   public:
    using Walks = decltype(std::declval<Kennel&>().walks(0));
    using Names = decltype(std::declval<Kennel&>().names());
    using Closures = decltype(std::declval<Kennel&>().closures());

    CppKennel() = default;
    CppKennel(const CppKennel&) = delete;
    CppKennel& operator=(const CppKennel&) = delete;

    ~CppKennel() override {
        for (auto& worker : storedWorkers) {
            worker.join();
        }
    }

    static std::int32_t walking() noexcept {
        return storedWalking.load();
    }

    Walks walks(std::int32_t count) override {
        auto [producer, source] = Walks::create(2);
        ++storedWalking;
        // clang-format off
        storedWorkers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                const Walk walk{"dog " + std::to_string(index), 10 * index, {"park", std::string(static_cast<std::size_t>(index), 'x')}, index % 2 == 0 ? std::optional<std::int32_t>(index) : std::nullopt};

                // A subscriber that cancels early cancels the stream, so the next send fails and the producer stops.
                if (producer.send(walk) != polyglue::Status::Ok) {
                    --storedWalking;
                    return;
                }
            }

            (void)producer.end();
            --storedWalking;
        });
        // clang-format on
        return std::move(source);
    }

    Names names() override {
        auto [producer, source] = Names::create(4);
        // clang-format off
        storedWorkers.emplace_back([producer = std::move(producer)]() mutable {
            for (const auto* name : {"Rex", "", "\xc3\x89t\xc3\xa9"}) {
                (void)producer.send(std::string(name));
            }

            (void)producer.end();
        });
        // clang-format on
        return std::move(source);
    }

    // The kennel is closed, so the stream ends with a failure before any item.
    Closures closures() override {
        auto [producer, source] = Closures::create();
        (void)producer.end(polyglue::Status::ProviderFailed);
        return std::move(source);
    }

    // Reads the walks and names a Java publisher produces, in order.
    std::string follow(std::shared_ptr<Breeder> breeder) override {
        auto litter = breeder->litter(3).subscribe();
        auto names = breeder->names().subscribe();
        std::string followed;

        while (const auto walk = litter.next()) {
            followed += walk->dog + ":" + std::to_string(walk->minutes) + ",";
        }

        while (const auto name = names.next()) {
            followed += "[" + *name + "]";
        }

        return followed;
    }

    // Returns the status of a Java publisher that fails after one item.
    std::int32_t trip(std::shared_ptr<Breeder> breeder) override {
        auto failing = breeder->failing().subscribe();

        try {
            while (failing.next()) {
            }

            return 0;
        } catch (const polyglue::RuntimeError& error) {
            return static_cast<std::int32_t>(error.status());
        }
    }

    // Reads two items of an endless Java publisher, then cancels it.
    std::int64_t sample(std::shared_ptr<Breeder> breeder) override {
        auto endless = breeder->endless().subscribe();
        const auto first = endless.next();
        const auto second = endless.next();
        endless.cancel();
        return first.value_or(0) + second.value_or(0);
    }

   private:
    std::vector<std::thread> storedWorkers;
    static inline std::atomic<std::int32_t> storedWalking{0};
};

}  // namespace app::ledger

#endif
