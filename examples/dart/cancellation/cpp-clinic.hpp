#pragma once

#include <optional>
#include <string>
#include <utility>

#include "clinic.hpp"

namespace clinic {

// Reads the token of a checkup, and keeps a slow treatment pending with its token until Dart cancels it or the check drops it.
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

        token.emplace(std::move(cancellation));
        pending.emplace(std::move(completion));
    }

    bool waiting() override {
        return pending.has_value();
    }

    void drop() override {
        if (pending) {
            (void)pending->complete(std::string("dropped"));
        }

        pending.reset();
        token.reset();
    }

   private:
    std::optional<polyglue::CancellationToken> token;
    std::optional<polyglue::Completion<std::string>> pending;
};

}  // namespace clinic
