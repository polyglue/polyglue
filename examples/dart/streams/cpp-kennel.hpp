#pragma once

#include <atomic>
#include <cstdint>
#include <kennel/Frame.hpp>
#include <kennel/Kennel.hpp>
#include <kennel/Walk.hpp>
#include <memory>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-tag.hpp"

namespace kennel {

// Produces walks and names from worker threads that wait for demand, and ends the closures stream with a failure.
class CppKennel final : public Kennel {
   public:
    using Walks = decltype(std::declval<Kennel&>().walks(0));
    using Names = decltype(std::declval<Kennel&>().names());
    using Closures = decltype(std::declval<Kennel&>().closures());
    using Tags = decltype(std::declval<Kennel&>().tags(0));
    using Photos = decltype(std::declval<Kennel&>().photos(0));
    using Frames = decltype(std::declval<Kennel&>().frames(0));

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
        (void)producer.fail(polyglue::Status::ProviderFailed, "The kennel is closed");
        return std::move(source);
    }

    // Each item is a reference to a new C++ tag, which Dart keeps after the item is read.
    Tags tags(int32_t count) override {
        auto [producer, source] = Tags::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                if (producer.send(std::make_shared<CppTag>("tag " + std::to_string(index))) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // Each frame holds a photo the worker releases after sending it.
    Frames frames(int32_t count) override {
        auto [producer, source] = Frames::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                const std::vector<std::uint8_t> bytes{static_cast<std::uint8_t>(index), 9};

                if (producer.send(Frame{"print " + std::to_string(index), polyglue::DataRef::copy(bytes)}) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // Each item owns its own shared bytes, filled with its index.
    Photos photos(int32_t count) override {
        auto [producer, source] = Photos::create(2);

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

   private:
    std::vector<std::thread> workers;
    static inline std::atomic<std::int32_t> storedWalking{0};
};

}  // namespace kennel
