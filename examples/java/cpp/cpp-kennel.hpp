#ifndef POLYGLUE_EXAMPLE_CPP_KENNEL_HPP
#define POLYGLUE_EXAMPLE_CPP_KENNEL_HPP

#include <atomic>
#include <cstdint>
#include <ledger/Breeder.hpp>
#include <ledger/Kennel.hpp>
#include <ledger/Snapshot.hpp>
#include <ledger/Visitor.hpp>
#include <ledger/Walk.hpp>
#include <memory>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-dog.hpp"

namespace app::ledger {

// Produces walks and names from worker threads that wait for demand, and ends the closures stream with a failure.
class CppKennel final : public Kennel {
   public:
    using Walks = decltype(std::declval<Kennel&>().walks(0));
    using Names = decltype(std::declval<Kennel&>().names());
    using Closures = decltype(std::declval<Kennel&>().closures());
    using Dogs = decltype(std::declval<Kennel&>().dogs(0));
    using Photos = decltype(std::declval<Kennel&>().photos(0));
    using Snapshots = decltype(std::declval<Kennel&>().snapshots(0));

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
        (void)producer.fail(polyglue::Status::ProviderFailed, "The kennel is closed");
        return std::move(source);
    }

    // Each item is a reference to a new C++ dog, which the reader keeps.
    Dogs dogs(std::int32_t count) override {
        auto [producer, source] = Dogs::create(2);

        storedWorkers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                if (producer.send(std::make_shared<CppDog>("dog " + std::to_string(index))) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // Each item owns its own shared bytes, filled with its index.
    Photos photos(std::int32_t count) override {
        auto [producer, source] = Photos::create(2);

        storedWorkers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                const std::vector<std::uint8_t> bytes(static_cast<std::size_t>(index + 1), static_cast<std::uint8_t>(index));

                if (producer.send(polyglue::DataRef::copy(bytes)) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // Joins the nicknames of the visitors a Java publisher produces.
    std::string nicknames(std::shared_ptr<Breeder> breeder) override {
        auto subscription = breeder->visitors().subscribe();
        std::string nicknames;

        while (const auto visitor = subscription.next()) {
            nicknames += (nicknames.empty() ? "" : ",") + (*visitor)->nickname();
        }

        return nicknames;
    }

    // Each snapshot holds a photo the worker releases after sending it.
    Snapshots snapshots(std::int32_t count) override {
        auto [producer, source] = Snapshots::create(2);

        storedWorkers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                const std::vector<std::uint8_t> bytes{static_cast<std::uint8_t>(index), 9};

                if (producer.send(Snapshot{"print " + std::to_string(index), polyglue::DataRef::copy(bytes)}) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // Names the labels and bytes of the snapshots a Java publisher produces.
    std::string snapshotLabels(std::shared_ptr<Breeder> breeder) override {
        auto subscription = breeder->snapshots().subscribe();
        std::string labels;

        while (const auto snapshot = subscription.next()) {
            labels += (labels.empty() ? "" : ",") + snapshot->label + ":";
            // clang-format off
            snapshot->photo.read([&](std::span<const std::uint8_t> bytes) {
                for (const auto byte : bytes) {
                    labels += std::to_string(byte);
                }
            });
            // clang-format on
        }

        return labels;
    }

    // Adds the sizes of the shared buffers a Java publisher produces.
    std::int64_t photoSizes(std::shared_ptr<Breeder> breeder) override {
        auto subscription = breeder->photos().subscribe();
        std::int64_t total = 0;

        while (const auto photo = subscription.next()) {
            total += static_cast<std::int64_t>(photo->size());
        }

        return total;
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

    // Returns the status of a Java publisher that fails after one item, or -1 when its message did not reach C++.
    std::int32_t trip(std::shared_ptr<Breeder> breeder) override {
        auto failing = breeder->failing().subscribe();

        try {
            while (failing.next()) {
            }

            return 0;
        } catch (const polyglue::RuntimeError& error) {
            const auto explained = std::string_view(error.what()) == "The breeder tripped" && error.details().phase() == "provider";
            return explained ? static_cast<std::int32_t>(error.status()) : -1;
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
