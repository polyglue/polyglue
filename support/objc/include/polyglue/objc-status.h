#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

FOUNDATION_EXPORT NSErrorDomain const PolyGlueObjcErrorDomain;

// A failed call's error carries the operation and phase the failing side published, next to its safe message in NSLocalizedDescriptionKey.
FOUNDATION_EXPORT NSErrorUserInfoKey const PolyGlueObjcErrorOperationKey;
FOUNDATION_EXPORT NSErrorUserInfoKey const PolyGlueObjcErrorPhaseKey;

// Each value is the matching status code of the C ABI.
typedef NS_ERROR_ENUM(PolyGlueObjcErrorDomain, PolyGlueStatus){
    PolyGlueStatusOk = 0,
    PolyGlueStatusInvalidArgument = 1,
    PolyGlueStatusInvalidDescriptor = 2,
    PolyGlueStatusInvalidOrigin = 3,
    PolyGlueStatusStaleHandle = 4,
    PolyGlueStatusWrongHandleKind = 5,
    PolyGlueStatusIncompatibleContract = 6,
    PolyGlueStatusIncompatibleAbi = 7,
    PolyGlueStatusClosedContext = 8,
    PolyGlueStatusInvalidState = 9,
    PolyGlueStatusResourceExhausted = 10,
    PolyGlueStatusDrainPending = 11,
    PolyGlueStatusInternalError = 12,
    PolyGlueStatusProviderFailed = 13,
    PolyGlueStatusCancelled = 14,
    PolyGlueStatusHostLost = 15,
    PolyGlueStatusNotReady = 16,
    PolyGlueStatusSchedulerRejected = 17,
    PolyGlueStatusClosedAttachment = 18,
    PolyGlueStatusMissingService = 19,
    PolyGlueStatusMissingStaticBinding = 20,
    PolyGlueStatusDuplicateStaticBinding = 21,
    PolyGlueStatusUnsupportedCapability = 22,
    PolyGlueStatusUnavailablePlatform = 23,
    PolyGlueStatusWrongExecutor = 24,
    PolyGlueStatusUnsupportedSync = 25,
    PolyGlueStatusReentrantWait = 26,
    PolyGlueStatusConversionFailed = 27,
    PolyGlueStatusPrecisionLoss = 28,
    PolyGlueStatusDeadlineExceeded = 29,
    PolyGlueStatusMissingBinary = 30,
} NS_SWIFT_NAME(ObjcStatus);

NS_ASSUME_NONNULL_END
