#ifndef POLYGLUE_EXAMPLE_CPP_INSTANT_PAYOUT_HPP
#define POLYGLUE_EXAMPLE_CPP_INSTANT_PAYOUT_HPP

#include <cstdint>
#include <ledger/InstantPayout.hpp>
#include <polyglue/async.hpp>
#include <string>

namespace app::ledger {

// An instant payout only C++ makes. Its provider also answers the wire it inherits from the payout.
class CppInstantPayout final : public InstantPayout {
   public:
    void wire(int64_t cents, polyglue::Completion<int64_t> completion) override {
        (void)completion.complete(cents - 25);
    }

    void receipt(polyglue::Completion<std::string> completion) override {
        (void)completion.complete(std::string("paid"));
    }

    int32_t fee() override {
        return 25;
    }
};

}  // namespace app::ledger

#endif
