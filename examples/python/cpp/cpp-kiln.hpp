#ifndef ATELIER_CPP_KILN_HPP
#define ATELIER_CPP_KILN_HPP

#include <atelier.hpp>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <polyglue/data-ref.hpp>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace atelier {

// Fires pieces on worker threads that wait for demand, so Python receives each piece only after it asked for it.
class CppKiln final : public Kiln::Provider {
   public:
    using Fired = decltype(std::declval<Kiln::Provider&>().fire(0));
    using Names = decltype(std::declval<Kiln::Provider&>().names());
    using Rulers = decltype(std::declval<Kiln::Provider&>().rulers(0));
    using Frames = decltype(std::declval<Kiln::Provider&>().frames(0));
    using Prints = decltype(std::declval<Kiln::Provider&>().prints(0));
    using Cracked = decltype(std::declval<Kiln::Provider&>().cracked());

    CppKiln() = default;
    CppKiln(const CppKiln&) = delete;
    CppKiln& operator=(const CppKiln&) = delete;

    ~CppKiln() override {
        for (auto& worker : storedWorkers) {
            worker.join();
        }
    }

    static std::int32_t burning() noexcept {
        return storedBurning.load();
    }

    Fired fire(std::int32_t count) override {
        auto [producer, source] = Fired::create(2);
        ++storedBurning;
        // clang-format off
        start([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                // A stream closed early cancels its subscription, so the next send fails and the worker stops.
                if (producer.send(Point{index, index * 2}) != polyglue::Status::Ok) {
                    --storedBurning;
                    return;
                }
            }

            (void)producer.end();
            --storedBurning;
        });
        // clang-format on
        return std::move(source);
    }

    Names names() override {
        auto [producer, source] = Names::create(4);
        // clang-format off
        start([producer = std::move(producer)]() mutable {
            for (const auto* name : {"vase", "", "\xc3\x89t\xc3\xa9"}) {
                (void)producer.send(std::string(name));
            }

            (void)producer.end();
        });
        // clang-format on
        return std::move(source);
    }

    // Each item is a reference to a new C++ ruler, which the reader keeps.
    Rulers rulers(std::int32_t count) override {
        auto [producer, source] = Rulers::create(2);
        // clang-format off
        start([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                if (producer.send(std::make_shared<CppRuler>()) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });
        // clang-format on
        return std::move(source);
    }

    // Each proof holds a photo the worker releases after sending it.
    Prints prints(std::int32_t count) override {
        auto [producer, source] = Prints::create(2);
        // clang-format off
        start([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                const std::vector<std::uint8_t> bytes{static_cast<std::uint8_t>(index), 9};

                if (producer.send(Proof{polyglue::DataRef::copy(bytes), "print " + std::to_string(index)}) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });
        // clang-format on
        return std::move(source);
    }

    // Each item owns its own shared bytes, filled with its index.
    Frames frames(std::int32_t count) override {
        auto [producer, source] = Frames::create(2);
        // clang-format off
        start([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                const std::vector<std::uint8_t> bytes(static_cast<std::size_t>(index + 1), static_cast<std::uint8_t>(index));

                if (producer.send(polyglue::DataRef::copy(bytes)) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });
        // clang-format on
        return std::move(source);
    }

    // The kiln cracked, so the stream ends with a failure before any piece.
    Cracked cracked() override {
        auto [producer, source] = Cracked::create();
        (void)producer.fail(polyglue::Status::ProviderFailed, "The kiln cracked");
        return std::move(source);
    }

    void glaze(std::int32_t count, polyglue::Completion<Cracked> completion) override {
        auto [producer, source] = Cracked::create(2);
        // clang-format off
        start([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                (void)producer.send(index);
            }

            (void)producer.end();
        });
        // clang-format on
        (void)completion.complete(std::move(source));
    }

   private:
    template <typename Work>
    void start(Work work) {
        const std::scoped_lock lock(storedMutex);
        storedWorkers.emplace_back(std::move(work));
    }

    std::mutex storedMutex;
    std::vector<std::thread> storedWorkers;
    static inline std::atomic<std::int32_t> storedBurning{0};
};

}  // namespace atelier

#endif
