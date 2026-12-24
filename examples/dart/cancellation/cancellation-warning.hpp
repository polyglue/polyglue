#pragma once

#include <polyglue/cancellation.h>

#include <memory>
#include <polyglue/cancellation-abi.hpp>
#include <polyglue/cancellation-source.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <utility>

#include "clinic.hpp"

namespace clinic {

// Observes a token through the C ABI and calls the nurse inside the notification, on the thread that cancels.
class CancellationWarning {
   public:
    CancellationWarning(std::shared_ptr<Nurse> nurse, polyglue::CancellationToken cancellation) : nurse(std::move(nurse)), cancellation(std::move(cancellation)) {
        polyglue::abi::Notification notification{this, notify, destroy};
        const auto token = polyglue::detail::CancellationAbi::token(this->cancellation);
        const auto status = polyglue_cancel_token_subscribe(token, &notification, &observer, nullptr);

        if (status != polyglue::Status::Ok) {
            throw polyglue::RuntimeError(static_cast<polyglue::Status>(status));
        }
    }

    CancellationWarning(const CancellationWarning&) = delete;
    CancellationWarning& operator=(const CancellationWarning&) = delete;

    ~CancellationWarning() {
        (void)polyglue_cancel_observer_release(observer, nullptr);
    }

    const std::string& text() const noexcept {
        return answer;
    }

   private:
    // No exception crosses the C ABI, so a failed call becomes the answer.
    static void POLYGLUE_CALL notify(void* data) {
        auto& warning = *static_cast<CancellationWarning*>(data);

        try {
            const polyglue::CancellationSource source;
            warning.answer = warning.nurse->triage("bob", source.token());
        } catch (const std::exception& error) {
            warning.answer = error.what();
        }
    }

    // The clinic owns the warning, so the notification has nothing to free.
    static void POLYGLUE_CALL destroy(void*) {}

    std::shared_ptr<Nurse> nurse;
    polyglue::CancellationToken cancellation;
    polyglue::abi::Token observer{};
    std::string answer;
};

}  // namespace clinic
