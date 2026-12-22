#ifndef POLYGLUE_RUNTIME_FAILURE_HPP
#define POLYGLUE_RUNTIME_FAILURE_HPP

#include <polyglue/error-details.h>

#include <array>
#include <cstddef>

#include "abi-boundary.hpp"

namespace polyglue {

// Publishes the error details of a failed C ABI function: its name as the operation, the runtime phase and a fixed message for its status.
class RuntimeFailure {
   public:
    static bool validOutput(abi::ErrorDetails* const* details) noexcept {
        return details == nullptr || AbiBoundary::aligned(details);
    }

    // An operation without an outcome yet has not failed, so a caller that polls it receives no details.
    static abi::Status report(abi::ErrorDetails** details, const char* function, abi::Status status) noexcept {
        if (status != Status::Ok && status != Status::NotReady && details != nullptr) {
            polyglue_error_details_publish(details, status, polyglue_error_text(function), polyglue_error_text("runtime"), polyglue_error_text(message(status)));
        }

        return status;
    }

   private:
    static constexpr std::array<const char*, static_cast<std::size_t>(Status::MissingBinary) + 1> messages{
        "The call succeeded",
        "An argument is missing, misaligned or out of range",
        "A descriptor has the wrong size or is missing a required member",
        "The handle belongs to another runtime",
        "The handle was already released",
        "The handle is of another kind",
        "The provider implements another version of this contract",
        "The caller and the runtime use different ABI versions",
        "The context is closed",
        "The object is not in a state that allows this call",
        "A resource limit was reached or memory ran out",
        "Work is still running and the drain has not finished",
        "The runtime failed unexpectedly",
        "The provider failed",
        "The operation was cancelled",
        "The host that runs this work has ended",
        "The operation has no outcome yet",
        "The executor rejected the task",
        "The attachment is closed",
        "No implementation is registered for this service",
        "No implementation is bound to this static operation",
        "This static operation is already bound",
        "The provider does not support this operation",
        "This operation is not available on this platform",
        "The call was made from the wrong executor",
        "This operation cannot run synchronously here",
        "Waiting here would block the work it waits for",
        "A value could not be converted",
        "A value would lose precision",
        "The deadline passed before the operation finished",
        "The app binary could not be opened",
    };

    static const char* message(abi::Status status) noexcept {
        return status < messages.size() ? messages[status] : "The call returned an unknown status";
    }
};

}  // namespace polyglue

#endif
