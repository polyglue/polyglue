#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/abi.h>

NS_ASSUME_NONNULL_BEGIN

FOUNDATION_EXPORT NSErrorDomain const PolyGlueObjcErrorDomain;

typedef NS_ERROR_ENUM(PolyGlueObjcErrorDomain, PolyGlueStatus){
    PolyGlueStatusOk = POLYGLUE_OK,
    PolyGlueStatusInvalidArgument = POLYGLUE_INVALID_ARGUMENT,
    PolyGlueStatusInvalidDescriptor = POLYGLUE_INVALID_DESCRIPTOR,
    PolyGlueStatusInvalidOrigin = POLYGLUE_INVALID_ORIGIN,
    PolyGlueStatusStaleHandle = POLYGLUE_STALE_HANDLE,
    PolyGlueStatusWrongHandleKind = POLYGLUE_WRONG_HANDLE_KIND,
    PolyGlueStatusIncompatibleContract = POLYGLUE_INCOMPATIBLE_CONTRACT,
    PolyGlueStatusIncompatibleAbi = POLYGLUE_INCOMPATIBLE_ABI,
    PolyGlueStatusClosedContext = POLYGLUE_CLOSED_CONTEXT,
    PolyGlueStatusInvalidState = POLYGLUE_INVALID_STATE,
    PolyGlueStatusResourceExhausted = POLYGLUE_RESOURCE_EXHAUSTED,
    PolyGlueStatusDrainPending = POLYGLUE_DRAIN_PENDING,
    PolyGlueStatusInternalError = POLYGLUE_INTERNAL_ERROR,
    PolyGlueStatusProviderFailed = POLYGLUE_PROVIDER_FAILED,
    PolyGlueStatusCancelled = POLYGLUE_CANCELLED,
    PolyGlueStatusHostLost = POLYGLUE_HOST_LOST,
    PolyGlueStatusNotReady = POLYGLUE_NOT_READY,
    PolyGlueStatusSchedulerRejected = POLYGLUE_SCHEDULER_REJECTED,
    PolyGlueStatusClosedAttachment = POLYGLUE_CLOSED_ATTACHMENT,
    PolyGlueStatusMissingService = POLYGLUE_MISSING_SERVICE,
    PolyGlueStatusMissingStaticBinding = POLYGLUE_MISSING_STATIC_BINDING,
    PolyGlueStatusDuplicateStaticBinding = POLYGLUE_DUPLICATE_STATIC_BINDING,
    PolyGlueStatusUnsupportedCapability = POLYGLUE_UNSUPPORTED_CAPABILITY,
    PolyGlueStatusUnavailablePlatform = POLYGLUE_UNAVAILABLE_PLATFORM,
    PolyGlueStatusWrongExecutor = POLYGLUE_WRONG_EXECUTOR,
    PolyGlueStatusUnsupportedSync = POLYGLUE_UNSUPPORTED_SYNC,
    PolyGlueStatusReentrantWait = POLYGLUE_REENTRANT_WAIT,
    PolyGlueStatusConversionFailed = POLYGLUE_CONVERSION_FAILED,
    PolyGlueStatusPrecisionLoss = POLYGLUE_PRECISION_LOSS,
    PolyGlueStatusDeadlineExceeded = POLYGLUE_DEADLINE_EXCEEDED,
} NS_SWIFT_NAME(ObjcStatus);

NS_ASSUME_NONNULL_END
