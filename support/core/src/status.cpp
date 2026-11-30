#include <polyglue/abi.h>

#include <array>

namespace {

constexpr std::array<const char*, PG_STATUS_LAST + 1> names{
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
    "CLOSED_REGISTRY",
    "MISSING_DEFAULT_SELECTION",
    "DUPLICATE_DEFAULT_SELECTION",
    "MISSING_SERVICE",
    "DUPLICATE_REGISTRATION",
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
};

}  // namespace

extern "C" const char* PG_CALL pg_status_name(pg_status status) {
    return status <= PG_STATUS_LAST ? names[status] : nullptr;
}
