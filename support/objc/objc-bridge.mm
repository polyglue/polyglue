#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-status.h>

#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>

#include <memory>

// The Objective-C status names the same codes as the C ABI.
static_assert(PolyGlueStatusOk == static_cast<NSInteger>(polyglue::Status::Ok));
static_assert(PolyGlueStatusInvalidArgument == static_cast<NSInteger>(polyglue::Status::InvalidArgument));
static_assert(PolyGlueStatusInvalidDescriptor == static_cast<NSInteger>(polyglue::Status::InvalidDescriptor));
static_assert(PolyGlueStatusInvalidOrigin == static_cast<NSInteger>(polyglue::Status::InvalidOrigin));
static_assert(PolyGlueStatusStaleHandle == static_cast<NSInteger>(polyglue::Status::StaleHandle));
static_assert(PolyGlueStatusWrongHandleKind == static_cast<NSInteger>(polyglue::Status::WrongHandleKind));
static_assert(PolyGlueStatusIncompatibleContract == static_cast<NSInteger>(polyglue::Status::IncompatibleContract));
static_assert(PolyGlueStatusIncompatibleAbi == static_cast<NSInteger>(polyglue::Status::IncompatibleAbi));
static_assert(PolyGlueStatusClosedContext == static_cast<NSInteger>(polyglue::Status::ClosedContext));
static_assert(PolyGlueStatusInvalidState == static_cast<NSInteger>(polyglue::Status::InvalidState));
static_assert(PolyGlueStatusResourceExhausted == static_cast<NSInteger>(polyglue::Status::ResourceExhausted));
static_assert(PolyGlueStatusDrainPending == static_cast<NSInteger>(polyglue::Status::DrainPending));
static_assert(PolyGlueStatusInternalError == static_cast<NSInteger>(polyglue::Status::InternalError));
static_assert(PolyGlueStatusProviderFailed == static_cast<NSInteger>(polyglue::Status::ProviderFailed));
static_assert(PolyGlueStatusCancelled == static_cast<NSInteger>(polyglue::Status::Cancelled));
static_assert(PolyGlueStatusHostLost == static_cast<NSInteger>(polyglue::Status::HostLost));
static_assert(PolyGlueStatusNotReady == static_cast<NSInteger>(polyglue::Status::NotReady));
static_assert(PolyGlueStatusSchedulerRejected == static_cast<NSInteger>(polyglue::Status::SchedulerRejected));
static_assert(PolyGlueStatusClosedAttachment == static_cast<NSInteger>(polyglue::Status::ClosedAttachment));
static_assert(PolyGlueStatusMissingService == static_cast<NSInteger>(polyglue::Status::MissingService));
static_assert(PolyGlueStatusMissingStaticBinding == static_cast<NSInteger>(polyglue::Status::MissingStaticBinding));
static_assert(PolyGlueStatusDuplicateStaticBinding == static_cast<NSInteger>(polyglue::Status::DuplicateStaticBinding));
static_assert(PolyGlueStatusUnsupportedCapability == static_cast<NSInteger>(polyglue::Status::UnsupportedCapability));
static_assert(PolyGlueStatusUnavailablePlatform == static_cast<NSInteger>(polyglue::Status::UnavailablePlatform));
static_assert(PolyGlueStatusWrongExecutor == static_cast<NSInteger>(polyglue::Status::WrongExecutor));
static_assert(PolyGlueStatusUnsupportedSync == static_cast<NSInteger>(polyglue::Status::UnsupportedSync));
static_assert(PolyGlueStatusReentrantWait == static_cast<NSInteger>(polyglue::Status::ReentrantWait));
static_assert(PolyGlueStatusConversionFailed == static_cast<NSInteger>(polyglue::Status::ConversionFailed));
static_assert(PolyGlueStatusPrecisionLoss == static_cast<NSInteger>(polyglue::Status::PrecisionLoss));
static_assert(PolyGlueStatusDeadlineExceeded == static_cast<NSInteger>(polyglue::Status::DeadlineExceeded));
static_assert(PolyGlueStatusMissingBinary == static_cast<NSInteger>(polyglue::Status::MissingBinary));

NSErrorDomain const PolyGlueObjcErrorDomain = @"PolyGlue";
NSErrorUserInfoKey const PolyGlueObjcErrorOperationKey = @"PolyGlueOperation";
NSErrorUserInfoKey const PolyGlueObjcErrorPhaseKey = @"PolyGluePhase";

namespace polyglue {

BOOL ObjcBridge::check(abi::Status status, NSError **error) {
    if (error != nullptr) {
        const char *name = polyglue_status_name(status);
        NSString *description = [NSString stringWithFormat:@"PolyGlue status %s (%u)", name != nullptr ? name : "UNKNOWN_STATUS", status];
        *error = status == Status::Ok ? nil : [NSError errorWithDomain:PolyGlueObjcErrorDomain code:static_cast<NSInteger>(status) userInfo:@{NSLocalizedDescriptionKey : description}];
    }

    return status == Status::Ok ? YES : NO;
}

void ObjcBridge::require(abi::Status status) {
    if (status != Status::Ok) {
        throw RuntimeError(static_cast<Status>(status));
    }
}

// A failed call reaches Objective-C with the details the other side published, and they are released here either way.
BOOL ObjcBridge::check(abi::Status status, abi::ErrorDetails *details, NSError **error) {
    const std::unique_ptr<abi::ErrorDetails, decltype(&polyglue_error_details_destroy)> owned(details, polyglue_error_details_destroy);

    if (!check(status, error) && error != nullptr && owned) {
        NSString *operation = ObjcBridge::text(polyglue_error_details_operation(owned.get()));
        NSString *phase = ObjcBridge::text(polyglue_error_details_phase(owned.get()));
        NSString *message = ObjcBridge::text(polyglue_error_details_message(owned.get()));
        NSString *description = message.length > 0 ? message : (*error).localizedDescription;
        *error = [NSError errorWithDomain:PolyGlueObjcErrorDomain code:static_cast<NSInteger>(status) userInfo:@{NSLocalizedDescriptionKey : description, PolyGlueObjcErrorOperationKey : operation, PolyGlueObjcErrorPhaseKey : phase}];
    }

    return status == Status::Ok ? YES : NO;
}

// An implementation's NSError keeps the operation and phase it carried from a nested call, and otherwise names this operation and the provider phase.
Status ObjcBridge::providerFailure(NSError *error, abi::ErrorDetails **details, const char *operation) {
    const auto status = providerFailure(error);
    NSString *reported = error.userInfo[PolyGlueObjcErrorOperationKey];
    NSString *phase = error.userInfo[PolyGlueObjcErrorPhaseKey];
    NSString *message = error.localizedDescription ?: @"";
    const char *name = reported.length > 0 ? reported.UTF8String : operation;
    const char *stage = phase.length > 0 ? phase.UTF8String : "provider";
    polyglue_error_details_publish(details, status, polyglue_error_text(name), polyglue_error_text(stage), polyglue_error_text(message.UTF8String));
    return status;
}

Status ObjcBridge::exceptionFailure(NSException *exception, abi::ErrorDetails **details, const char *operation) {
    NSString *message = exception.reason ?: exception.name;
    polyglue_error_details_publish(details, Status::ProviderFailed, polyglue_error_text(operation), polyglue_error_text("provider"), polyglue_error_text(message.UTF8String));
    return Status::ProviderFailed;
}

NSString *ObjcBridge::text(abi::BytesView view) {
    if (view.size == 0) {
        return @"";
    }

    return [[NSString alloc] initWithBytes:view.data length:static_cast<NSUInteger>(view.size) encoding:NSUTF8StringEncoding] ?: @"";
}

// A PolyGlue error keeps its status. NotReady and DrainPending describe a wait and never the outcome of an operation, so the runtime refuses them as one.
Status ObjcBridge::providerFailure(NSError *error) {
    const auto code = error.code;
    const auto defined = code > static_cast<NSInteger>(Status::Ok) && code <= static_cast<NSInteger>(Status::MissingBinary);
    const auto waits = code == static_cast<NSInteger>(Status::NotReady) || code == static_cast<NSInteger>(Status::DrainPending);

    if ([error.domain isEqualToString:PolyGlueObjcErrorDomain] && defined && !waits) {
        return static_cast<Status>(code);
    }

    return Status::ProviderFailed;
}

void POLYGLUE_CALL ObjcBridge::destroyProvider(void *cookie) {
    @autoreleasepool {
        id provider = (__bridge_transfer id)cookie;
        (void)provider;
    }
}

}  // namespace polyglue
