#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-status.h>

// The Objective-C status names the same codes as the C ABI.
static_assert(PolyGlueStatusOk == POLYGLUE_OK);
static_assert(PolyGlueStatusInvalidArgument == POLYGLUE_INVALID_ARGUMENT);
static_assert(PolyGlueStatusInvalidDescriptor == POLYGLUE_INVALID_DESCRIPTOR);
static_assert(PolyGlueStatusInvalidOrigin == POLYGLUE_INVALID_ORIGIN);
static_assert(PolyGlueStatusStaleHandle == POLYGLUE_STALE_HANDLE);
static_assert(PolyGlueStatusWrongHandleKind == POLYGLUE_WRONG_HANDLE_KIND);
static_assert(PolyGlueStatusIncompatibleContract == POLYGLUE_INCOMPATIBLE_CONTRACT);
static_assert(PolyGlueStatusIncompatibleAbi == POLYGLUE_INCOMPATIBLE_ABI);
static_assert(PolyGlueStatusClosedContext == POLYGLUE_CLOSED_CONTEXT);
static_assert(PolyGlueStatusInvalidState == POLYGLUE_INVALID_STATE);
static_assert(PolyGlueStatusResourceExhausted == POLYGLUE_RESOURCE_EXHAUSTED);
static_assert(PolyGlueStatusDrainPending == POLYGLUE_DRAIN_PENDING);
static_assert(PolyGlueStatusInternalError == POLYGLUE_INTERNAL_ERROR);
static_assert(PolyGlueStatusProviderFailed == POLYGLUE_PROVIDER_FAILED);
static_assert(PolyGlueStatusCancelled == POLYGLUE_CANCELLED);
static_assert(PolyGlueStatusHostLost == POLYGLUE_HOST_LOST);
static_assert(PolyGlueStatusNotReady == POLYGLUE_NOT_READY);
static_assert(PolyGlueStatusSchedulerRejected == POLYGLUE_SCHEDULER_REJECTED);
static_assert(PolyGlueStatusClosedAttachment == POLYGLUE_CLOSED_ATTACHMENT);
static_assert(PolyGlueStatusMissingService == POLYGLUE_MISSING_SERVICE);
static_assert(PolyGlueStatusMissingStaticBinding == POLYGLUE_MISSING_STATIC_BINDING);
static_assert(PolyGlueStatusDuplicateStaticBinding == POLYGLUE_DUPLICATE_STATIC_BINDING);
static_assert(PolyGlueStatusUnsupportedCapability == POLYGLUE_UNSUPPORTED_CAPABILITY);
static_assert(PolyGlueStatusUnavailablePlatform == POLYGLUE_UNAVAILABLE_PLATFORM);
static_assert(PolyGlueStatusWrongExecutor == POLYGLUE_WRONG_EXECUTOR);
static_assert(PolyGlueStatusUnsupportedSync == POLYGLUE_UNSUPPORTED_SYNC);
static_assert(PolyGlueStatusReentrantWait == POLYGLUE_REENTRANT_WAIT);
static_assert(PolyGlueStatusConversionFailed == POLYGLUE_CONVERSION_FAILED);
static_assert(PolyGlueStatusPrecisionLoss == POLYGLUE_PRECISION_LOSS);
static_assert(PolyGlueStatusDeadlineExceeded == POLYGLUE_DEADLINE_EXCEEDED);

NSErrorDomain const PolyGlueObjcErrorDomain = @"PolyGlue";

namespace polyglue {

BOOL ObjcBridge::check(polyglue_status status, NSError **error) {
    if (error != nullptr) {
        const char *name = polyglue_status_name(status);
        NSString *description = [NSString stringWithFormat:@"PolyGlue status %s (%u)", name != nullptr ? name : "UNKNOWN_STATUS", status];
        *error = status == POLYGLUE_OK ? nil : [NSError errorWithDomain:PolyGlueObjcErrorDomain code:status userInfo:@{NSLocalizedDescriptionKey : description}];
    }

    return status == POLYGLUE_OK ? YES : NO;
}

polyglue_status ObjcBridge::providerFailure(NSError *error) {
    if ([error.domain isEqualToString:PolyGlueObjcErrorDomain] && error.code > POLYGLUE_OK && error.code <= POLYGLUE_PROVIDER_FAILED) {
        return static_cast<polyglue_status>(error.code);
    }

    return POLYGLUE_PROVIDER_FAILED;
}

// An async implementation may also report cancellation, which a synchronous one never does.
polyglue_status ObjcBridge::asyncFailure(NSError *error) {
    if ([error.domain isEqualToString:PolyGlueObjcErrorDomain] && error.code == POLYGLUE_CANCELLED) {
        return POLYGLUE_CANCELLED;
    }

    return providerFailure(error);
}

void POLYGLUE_CALL ObjcBridge::destroyProvider(void *cookie) {
    @autoreleasepool {
        id provider = (__bridge_transfer id)cookie;
        (void)provider;
    }
}

}  // namespace polyglue
