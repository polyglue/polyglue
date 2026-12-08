#ifndef POLYGLUE_EXAMPLE_CPP_CLINIC_HPP
#define POLYGLUE_EXAMPLE_CPP_CLINIC_HPP

#include <optional>
#include <string>
#include <utility>

#include "ledger.hpp"

namespace app::ledger {

// Reads the token of a checkup, and keeps a slow treatment pending with its token until Java cancels it or the check drops it.
class CppClinic final : public Clinic::Provider {
   public:
    std::string checkup(std::string name, polyglue::CancellationToken cancellation) override {
        return cancellation.requested() ? "late " + name : "checked " + name;
    }

    void treat(std::string name, polyglue::CancellationToken cancellation, polyglue::Completion<std::string> completion) override {
        if (name != "slow") {
            (void)completion.complete("treated " + name);
            return;
        }

        storedToken.emplace(std::move(cancellation));
        storedPending.emplace(std::move(completion));
    }

    bool waiting() override {
        return storedPending.has_value();
    }

    void drop() override {
        if (storedPending) {
            (void)storedPending->complete(std::string("dropped"));
        }

        storedPending.reset();
        storedToken.reset();
    }

   private:
    std::optional<polyglue::CancellationToken> storedToken;
    std::optional<polyglue::Completion<std::string>> storedPending;
};

}  // namespace app::ledger

#endif
