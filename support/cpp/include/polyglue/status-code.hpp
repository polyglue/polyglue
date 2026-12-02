#ifndef POLYGLUE_STATUS_CODE_HPP
#define POLYGLUE_STATUS_CODE_HPP

#include <polyglue/abi.h>

#include <cstdint>
#include <polyglue/status.hpp>

namespace polyglue {

// The C ABI carries a status as its numeric code, and C++ code sees the same value as a Status. A code outside the ABI range is an internal error, because the ABI gives it no other meaning.
class StatusCode {
   public:
    static constexpr Status from(std::uint32_t code) noexcept {
        if (code > static_cast<std::uint32_t>(Status::MissingBinary)) {
            return Status::InternalError;
        }

        return static_cast<Status>(code);
    }

    static constexpr std::uint32_t code(Status status) noexcept {
        return static_cast<std::uint32_t>(status);
    }
};

namespace detail {

static_assert(static_cast<std::uint32_t>(Status::Ok) == POLYGLUE_OK);
static_assert(static_cast<std::uint32_t>(Status::InvalidArgument) == POLYGLUE_INVALID_ARGUMENT);
static_assert(static_cast<std::uint32_t>(Status::InvalidDescriptor) == POLYGLUE_INVALID_DESCRIPTOR);
static_assert(static_cast<std::uint32_t>(Status::InvalidOrigin) == POLYGLUE_INVALID_ORIGIN);
static_assert(static_cast<std::uint32_t>(Status::StaleHandle) == POLYGLUE_STALE_HANDLE);
static_assert(static_cast<std::uint32_t>(Status::WrongHandleKind) == POLYGLUE_WRONG_HANDLE_KIND);
static_assert(static_cast<std::uint32_t>(Status::IncompatibleContract) == POLYGLUE_INCOMPATIBLE_CONTRACT);
static_assert(static_cast<std::uint32_t>(Status::IncompatibleAbi) == POLYGLUE_INCOMPATIBLE_ABI);
static_assert(static_cast<std::uint32_t>(Status::ClosedContext) == POLYGLUE_CLOSED_CONTEXT);
static_assert(static_cast<std::uint32_t>(Status::InvalidState) == POLYGLUE_INVALID_STATE);
static_assert(static_cast<std::uint32_t>(Status::ResourceExhausted) == POLYGLUE_RESOURCE_EXHAUSTED);
static_assert(static_cast<std::uint32_t>(Status::DrainPending) == POLYGLUE_DRAIN_PENDING);
static_assert(static_cast<std::uint32_t>(Status::InternalError) == POLYGLUE_INTERNAL_ERROR);
static_assert(static_cast<std::uint32_t>(Status::ProviderFailed) == POLYGLUE_PROVIDER_FAILED);
static_assert(static_cast<std::uint32_t>(Status::Cancelled) == POLYGLUE_CANCELLED);
static_assert(static_cast<std::uint32_t>(Status::HostLost) == POLYGLUE_HOST_LOST);
static_assert(static_cast<std::uint32_t>(Status::NotReady) == POLYGLUE_NOT_READY);
static_assert(static_cast<std::uint32_t>(Status::SchedulerRejected) == POLYGLUE_SCHEDULER_REJECTED);
static_assert(static_cast<std::uint32_t>(Status::ClosedAttachment) == POLYGLUE_CLOSED_ATTACHMENT);
static_assert(static_cast<std::uint32_t>(Status::MissingService) == POLYGLUE_MISSING_SERVICE);
static_assert(static_cast<std::uint32_t>(Status::MissingStaticBinding) == POLYGLUE_MISSING_STATIC_BINDING);
static_assert(static_cast<std::uint32_t>(Status::DuplicateStaticBinding) == POLYGLUE_DUPLICATE_STATIC_BINDING);
static_assert(static_cast<std::uint32_t>(Status::UnsupportedCapability) == POLYGLUE_UNSUPPORTED_CAPABILITY);
static_assert(static_cast<std::uint32_t>(Status::UnavailablePlatform) == POLYGLUE_UNAVAILABLE_PLATFORM);
static_assert(static_cast<std::uint32_t>(Status::WrongExecutor) == POLYGLUE_WRONG_EXECUTOR);
static_assert(static_cast<std::uint32_t>(Status::UnsupportedSync) == POLYGLUE_UNSUPPORTED_SYNC);
static_assert(static_cast<std::uint32_t>(Status::ReentrantWait) == POLYGLUE_REENTRANT_WAIT);
static_assert(static_cast<std::uint32_t>(Status::ConversionFailed) == POLYGLUE_CONVERSION_FAILED);
static_assert(static_cast<std::uint32_t>(Status::PrecisionLoss) == POLYGLUE_PRECISION_LOSS);
static_assert(static_cast<std::uint32_t>(Status::DeadlineExceeded) == POLYGLUE_DEADLINE_EXCEEDED);
static_assert(static_cast<std::uint32_t>(Status::MissingBinary) == POLYGLUE_MISSING_BINARY);
static_assert(static_cast<std::uint32_t>(Status::MissingBinary) == POLYGLUE_STATUS_LAST);

}  // namespace detail

}  // namespace polyglue

#endif
