#ifndef LEDGER_CPP_BANK_HPP
#define LEDGER_CPP_BANK_HPP

#include "ledger.hpp"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <utility>
#include <vector>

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

    void close(polyglue::Completion<void> completion) override {
        (void)completion.complete();
    }

   private:
    std::mutex storedMutex;
    std::vector<polyglue::Completion<Amount>> storedPending;
    static inline std::atomic<int32_t> storedOpened{0};
};

}  // namespace app::ledger

#endif
