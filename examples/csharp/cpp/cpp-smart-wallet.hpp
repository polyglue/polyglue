#ifndef APP_LEDGER_CPP_SMART_WALLET_HPP
#define APP_LEDGER_CPP_SMART_WALLET_HPP

#include <cstdint>
#include <polyglue/async-completion.hpp>
#include <string>

#include "ledger.hpp"

namespace app::ledger {

// A smart wallet only C++ makes. Its provider also answers the payment it inherits from the wallet.
class CppSmartWallet final : public SmartWallet::Provider {
   public:
    void pay(int64_t cents, polyglue::Completion<int64_t> completion) override {
        (void)completion.complete(cents - 25);
    }

    void receipt(polyglue::Completion<std::string> completion) override {
        (void)completion.complete(std::string("paid"));
    }

    int32_t cards() override {
        return 3;
    }
};

}  // namespace app::ledger

#endif
