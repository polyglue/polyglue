#ifndef APP_ADVANCED_CPP_TIMER_HPP
#define APP_ADVANCED_CPP_TIMER_HPP

#include <cstdint>
#include <optional>
#include <utility>

#include "advanced.hpp"

namespace app::advanced::fixture {

// Answers at once for a positive size and otherwise keeps the operation open, so only the caller's cancellation can end it.
class CppTimer final : public Timer::Provider {
   public:
    int32_t probe(int32_t size, polyglue::CancellationToken cancellation) override {
        return cancellation.requested() ? -1 : size;
    }

    void wait(int32_t size, polyglue::CancellationToken cancellation, polyglue::Completion<int32_t> completion) override {
        if (size > 0) {
            (void)completion.complete(size);
            return;
        }

        storedToken.emplace(std::move(cancellation));
        storedPending.emplace(std::move(completion));
    }

    void linger(int32_t size, polyglue::Completion<int32_t> completion) override {
        if (size > 0) {
            (void)completion.complete(size);
            return;
        }

        storedLingering.emplace(std::move(completion));
    }

   private:
    std::optional<polyglue::CancellationToken> storedToken;
    std::optional<polyglue::Completion<int32_t>> storedPending;
    std::optional<polyglue::Completion<int32_t>> storedLingering;
};

}  // namespace app::advanced::fixture

#endif
