#ifndef POLYGLUE_STATUS_HPP
#define POLYGLUE_STATUS_HPP

#include <polyglue/abi.h>

#include <cstdint>

namespace polyglue {

enum class Status : std::uint32_t {
    Ok = POLYGLUE_OK,
    InvalidArgument = POLYGLUE_INVALID_ARGUMENT,
    InvalidDescriptor = POLYGLUE_INVALID_DESCRIPTOR,
    InvalidOrigin = POLYGLUE_INVALID_ORIGIN,
    StaleHandle = POLYGLUE_STALE_HANDLE,
    WrongHandleKind = POLYGLUE_WRONG_HANDLE_KIND,
    IncompatibleContract = POLYGLUE_INCOMPATIBLE_CONTRACT,
    IncompatibleAbi = POLYGLUE_INCOMPATIBLE_ABI,
    ClosedContext = POLYGLUE_CLOSED_CONTEXT,
    InvalidState = POLYGLUE_INVALID_STATE,
    ResourceExhausted = POLYGLUE_RESOURCE_EXHAUSTED,
    DrainPending = POLYGLUE_DRAIN_PENDING,
    InternalError = POLYGLUE_INTERNAL_ERROR,
    ProviderFailed = POLYGLUE_PROVIDER_FAILED,
    Cancelled = POLYGLUE_CANCELLED,
    HostLost = POLYGLUE_HOST_LOST,
    NotReady = POLYGLUE_NOT_READY,
    SchedulerRejected = POLYGLUE_SCHEDULER_REJECTED,
    ClosedAttachment = POLYGLUE_CLOSED_ATTACHMENT,
    MissingService = POLYGLUE_MISSING_SERVICE,
    MissingStaticBinding = POLYGLUE_MISSING_STATIC_BINDING,
    DuplicateStaticBinding = POLYGLUE_DUPLICATE_STATIC_BINDING,
    UnsupportedCapability = POLYGLUE_UNSUPPORTED_CAPABILITY,
    UnavailablePlatform = POLYGLUE_UNAVAILABLE_PLATFORM,
    WrongExecutor = POLYGLUE_WRONG_EXECUTOR,
    UnsupportedSync = POLYGLUE_UNSUPPORTED_SYNC,
    ReentrantWait = POLYGLUE_REENTRANT_WAIT,
    ConversionFailed = POLYGLUE_CONVERSION_FAILED,
    PrecisionLoss = POLYGLUE_PRECISION_LOSS,
    DeadlineExceeded = POLYGLUE_DEADLINE_EXCEEDED,
};

}  // namespace polyglue

#endif
