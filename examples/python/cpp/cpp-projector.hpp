#ifndef ATELIER_CPP_PROJECTOR_HPP
#define ATELIER_CPP_PROJECTOR_HPP

#include <atelier/FilmLab.hpp>
#include <atelier/FilmValue.hpp>
#include <atelier/Progress.hpp>
#include <atelier/Projector.hpp>
#include <atelier/Reel.hpp>
#include <cstdint>
#include <memory>
#include <polyglue/data-ref-abi.hpp>
#include <polyglue/data-ref.hpp>
#include <polyglue/runtime-error.hpp>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace atelier {

// Reads the films Python hands over, and calls its alarms from foreign code that waits for another thread, as a platform library does when it frees a buffer.
class CppProjector final : public Projector {
   public:
    CppProjector() = default;
    CppProjector(const CppProjector&) = delete;
    CppProjector& operator=(const CppProjector&) = delete;

    std::uint32_t measure(FilmValue film) override { return CppProjector::sum(film); }

    std::uint32_t splice(std::vector<FilmValue> films) override {
        std::uint32_t total = 0;

        for (const auto& film : films) {
            total += CppProjector::sum(film);
        }

        return total;
    }

    Reel rewind(Reel reel) override { return reel; }

    void rewindLater(Reel reel, polyglue::Completion<Reel> completion) override { (void)completion.complete(std::move(reel)); }

    std::uint32_t screen(std::shared_ptr<FilmLab> lab) override {
        auto reels = lab->reels().subscribe();
        std::uint32_t total = 0;

        while (const auto reel = reels.next()) {
            total += CppProjector::sum(reel->film);
        }

        return total;
    }

    polyglue::DataRef rented(Progress alarm) override {
        auto rented = std::make_unique<Rented>(std::move(alarm));
        polyglue::abi::Token context{};
        polyglue::abi::Token owner{};
        CppProjector::require(polyglue_runtime_context(&context, nullptr));
        CppProjector::require(polyglue_data_adopt(context, rented->bytes, sizeof(rented->bytes), CppProjector::giveBack, rented.get(), &owner, nullptr));
        rented.release();
        auto photo = polyglue::detail::DataRefAbi::retain(owner);
        polyglue_data_release(owner, nullptr);
        return photo;
    }

    void guard(Progress alarm, polyglue::Completion<void> completion) override {
        const auto held = std::make_shared<polyglue::Completion<void>>(std::move(completion));
        // The stop owns the completion, because an operation keeps its projector alive and a projector that stored the completion would never go away.
        // clang-format off
        const auto watched = held->onCancel([alarm = std::move(alarm), held] {
            CppProjector::ring(alarm);
            (void)held->fail(polyglue::Status::Cancelled);
        });
        // clang-format on

        if (watched != polyglue::Status::Ok) {
            (void)held->fail(watched);
        }
    }

   private:
    struct Rented {
        explicit Rented(Progress alarm) : alarm(std::move(alarm)) {}

        Progress alarm;
        std::uint8_t bytes[2] = {5, 6};
    };

    static void require(polyglue::abi::Status status) {
        if (status != polyglue::Status::Ok) {
            throw polyglue::RuntimeError(static_cast<polyglue::Status>(status));
        }
    }

    static std::uint32_t sum(const FilmValue& film) {
        std::uint32_t total = 0;

        for (const auto byte : film.photo.bytes()) {
            total += byte;
        }

        return total;
    }

    // Another thread calls Python while this one waits, so the call ends only when this thread left the interpreter lock.
    static void ring(const Progress& alarm) {
        // clang-format off
        std::thread([&alarm] { (void)alarm(1, 1); }).join();
        // clang-format on
    }

    static void POLYGLUE_CALL giveBack(void* cookie, std::uint8_t*, std::uint64_t) {
        const std::unique_ptr<Rented> rented(static_cast<Rented*>(cookie));
        CppProjector::ring(rented->alarm);
    }
};

}  // namespace atelier

#endif
