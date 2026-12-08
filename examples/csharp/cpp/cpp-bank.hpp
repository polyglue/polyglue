#ifndef LEDGER_CPP_BANK_HPP
#define LEDGER_CPP_BANK_HPP

#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <utility>
#include <vector>

#include "ledger.hpp"

namespace app::ledger {

// Settles at once for a delay of zero or more, and keeps a negative delay pending so the caller can cancel it.
class CppBank final : public Bank::Provider {
   public:
    CppBank() noexcept {
        ++storedOpened;
    }

    // The banks C++ has opened, so a check can prove that shared() opens one bank and create() opens a new one each time.
    static int32_t opened() noexcept {
        return storedOpened.load();
    }

    void settle(int32_t delay, polyglue::Completion<Amount> completion) override {
        if (delay >= 0) {
            (void)completion.complete(Amount{static_cast<int64_t>(delay) * 100, "BRL"});
            return;
        }

        if (delay == -2) {
            (void)completion.fail(polyglue::Status::InvalidArgument, "The bank cannot settle in the past");
            return;
        }

        const std::lock_guard lock(storedMutex);
        storedPending.push_back(std::move(completion));
    }

    // Answers with a stamped copy of the deposit slip, and keeps the slip it received until then.
    void deposit(polyglue::DataRef slip, polyglue::Completion<polyglue::DataRef> completion) override {
        auto stamped = slip.bytes();
        stamped.push_back(0xAA);
        (void)completion.complete(polyglue::DataRef::copy(stamped));
    }

    void close(polyglue::Completion<void> completion) override {
        (void)completion.complete();
    }

    // Holds the request and its declared token, so the caller can cancel it and check that the token saw the cancellation.
    void hold(polyglue::CancellationToken token, polyglue::Completion<std::string> completion) override {
        const std::lock_guard lock(storedMutex);
        storedToken.emplace(std::move(token));
        storedHeld.push_back(std::move(completion));
    }

    bool heldCancelled() override {
        const std::lock_guard lock(storedMutex);
        return storedToken.has_value() && storedToken->requested();
    }

   private:
    std::mutex storedMutex;
    std::vector<polyglue::Completion<Amount>> storedPending;
    std::vector<polyglue::Completion<std::string>> storedHeld;
    std::optional<polyglue::CancellationToken> storedToken;
    static inline std::atomic<int32_t> storedOpened{0};
};

}  // namespace app::ledger

#endif
