#pragma once

#include <atomic>
#include <cstdint>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "kennel.hpp"

namespace kennel {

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
        for (auto& worker : workers) {
            worker.join();
        }
    }

    static std::int32_t walking() noexcept {
        return storedWalking.load();
    }

    Walks walks(int32_t count) override {
        auto [producer, source] = Walks::create(2);
        ++storedWalking;

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                const Walk walk{"dog " + std::to_string(index), 10 * index, {"park", std::string(static_cast<std::size_t>(index), 'x')}, index % 2 == 0 ? std::optional<int32_t>(index) : std::nullopt};

                // A listener that stops early cancels the stream, so the next send fails and the producer stops.
                if (producer.send(walk) != polyglue::Status::Ok) {
                    --storedWalking;
                    return;
                }
            }

            (void)producer.end();
            --storedWalking;
        });

        return std::move(source);
    }

    Names names() override {
        auto [producer, source] = Names::create(4);

        workers.emplace_back([producer = std::move(producer)]() mutable {
            for (const auto* name : {"Rex", "", "\xc3\x89t\xc3\xa9"}) {
                (void)producer.send(std::string(name));
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // The kennel is closed, so the stream ends with a failure before any item.
    Closures closures() override {
        auto [producer, source] = Closures::create();
        (void)producer.end(polyglue::Status::ProviderFailed);
        return std::move(source);
    }

   private:
    std::vector<std::thread> workers;
    static inline std::atomic<std::int32_t> storedWalking{0};
};

}  // namespace kennel
