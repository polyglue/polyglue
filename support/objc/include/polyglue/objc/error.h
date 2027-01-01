#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// The domain of every NSError of the generated API. Its localizedDescription is a safe message.
FOUNDATION_EXPORT NSErrorDomain const PolyGlueErrorDomain;

/// The operation of the IDL that failed, such as shop.Cart.add.
FOUNDATION_EXPORT NSErrorUserInfoKey const PolyGlueErrorOperationKey;

/// Where it failed, such as call or provider.
FOUNDATION_EXPORT NSErrorUserInfoKey const PolyGlueErrorPhaseKey;

typedef NS_ERROR_ENUM(PolyGlueErrorDomain, PolyGlueStatus){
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
    PolyGlueStatusUnsupportedCapability = 20,
    PolyGlueStatusUnavailablePlatform = 21,
    PolyGlueStatusWrongExecutor = 22,
    PolyGlueStatusReentrantWait = 23,
    PolyGlueStatusConversionFailed = 24,
    PolyGlueStatusPrecisionLoss = 25,
    PolyGlueStatusDeadlineExceeded = 26,
    PolyGlueStatusMissingBinary = 27,
} NS_SWIFT_NAME(ObjcStatus);

NS_ASSUME_NONNULL_END
