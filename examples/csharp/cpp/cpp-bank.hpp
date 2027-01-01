#ifndef LEDGER_CPP_BANK_HPP
#define LEDGER_CPP_BANK_HPP

#include <atomic>
#include <cstdint>
#include <ledger/Amount.hpp>
#include <ledger/Bank.hpp>
#include <mutex>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <utility>
#include <vector>

namespace app::ledger {

// Settles at once for a delay of zero or more, and keeps a negative delay pending so the caller can cancel it.
class CppBank final : public Bank {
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

    // Holds the request, so the caller can cancel it and check that C++ saw the cancellation.
    void hold(polyglue::Completion<std::string> completion) override {
        const std::lock_guard lock(storedMutex);
        storedHeld.emplace(std::move(completion));
    }

    // Reports whether the caller cancelled the held request, and lets a cancelled request go.
    bool heldCancelled() override {
        return takeCancelled().has_value();
    }

   private:
    // Takes the cancelled request out under the lock, so it ends after the lock is released.
    std::optional<polyglue::Completion<std::string>> takeCancelled() {
        const std::lock_guard lock(storedMutex);

        if (!storedHeld || !storedHeld->cancelled()) {
            return std::nullopt;
        }

        return std::exchange(storedHeld, std::nullopt);
    }

    std::mutex storedMutex;
    std::vector<polyglue::Completion<Amount>> storedPending;
    std::optional<polyglue::Completion<std::string>> storedHeld;
    static inline std::atomic<int32_t> storedOpened{0};
};

}  // namespace app::ledger

#endif
