#include <polyglue/abi.h>

#include <array>
#include <cstddef>

namespace polyglue {

class StatusNames {
   public:
    static constexpr std::array<const char*, static_cast<std::size_t>(Status::MissingBinary) + 1> names{
        "OK",
        "INVALID_ARGUMENT",
        "INVALID_DESCRIPTOR",
        "INVALID_ORIGIN",
        "STALE_HANDLE",
        "WRONG_HANDLE_KIND",
        "INCOMPATIBLE_CONTRACT",
        "INCOMPATIBLE_ABI",
        "CLOSED_CONTEXT",
        "INVALID_STATE",
        "RESOURCE_EXHAUSTED",
        "DRAIN_PENDING",
        "INTERNAL_ERROR",
        "PROVIDER_FAILED",
        "CANCELLED",
        "HOST_LOST",
        "NOT_READY",
        "SCHEDULER_REJECTED",
        "CLOSED_ATTACHMENT",
        "MISSING_SERVICE",
        "MISSING_STATIC_BINDING",
        "DUPLICATE_STATIC_BINDING",
        "UNSUPPORTED_CAPABILITY",
        "UNAVAILABLE_PLATFORM",
        "WRONG_EXECUTOR",
        "UNSUPPORTED_SYNC",
        "REENTRANT_WAIT",
        "CONVERSION_FAILED",
        "PRECISION_LOSS",
        "DEADLINE_EXCEEDED",
        "MISSING_BINARY",
    };
};

}  // namespace polyglue

using polyglue::StatusNames;

extern "C" const char* POLYGLUE_CALL polyglue_status_name(polyglue_status status) {
    return status <= polyglue::Status::MissingBinary ? StatusNames::names[static_cast<std::size_t>(status)] : nullptr;
}
