#pragma once

#include <deque>
#include <mutex>
#include <polyglue/runtime-error.hpp>
#include <string>
#include <string_view>
#include <utility>

namespace harbor {

// Keeps how the calls to Dart ended, in the order they ended.
class Outcomes {
   public:
    static void add(std::string outcome) {
        const std::lock_guard lock(mutex);
        pending.push_back(std::move(outcome));
    }

    static std::string take() {
        const std::lock_guard lock(mutex);

        if (pending.empty()) {
            return {};
        }

        auto outcome = std::move(pending.front());
        pending.pop_front();
        return outcome;
    }

    // Runs a call and describes its result, or its failure with the status, operation, phase and message Dart reported.
    template <typename Call>
    static std::string of(Call call) {
        try {
            return call();
        } catch (const polyglue::RuntimeError& error) {
            const auto& details = error.details();
            return std::string(name(error.status())) + " " + std::string(details.operation()) + " " + std::string(details.phase()) + ": " + error.what();
        }
    }

   private:
    static std::string_view name(polyglue::Status status) {
        switch (status) {
            case polyglue::Status::InvalidDescriptor:
                return "invalidDescriptor";
            case polyglue::Status::ClosedContext:
                return "closedContext";
            case polyglue::Status::InvalidState:
                return "invalidState";
            case polyglue::Status::ProviderFailed:
                return "providerFailed";
            default:
                return "other";
        }
    }

    static inline std::mutex mutex;
    static inline std::deque<std::string> pending;
};

}  // namespace harbor
