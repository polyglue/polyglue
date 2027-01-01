#import <polyglue/objc/error.h>
#include <polyglue/objc/failures.hpp>

// The Objective-C names stand for the codes of the C ABI.
static_assert(PolyGlueStatusOk == static_cast<NSInteger>(polyglue::Status::Ok) && PolyGlueStatusMissingBinary == static_cast<NSInteger>(polyglue::Status::MissingBinary));

NSErrorDomain const PolyGlueErrorDomain = @"PolyGlueErrorDomain";
NSErrorUserInfoKey const PolyGlueErrorOperationKey = @"PolyGlueOperation";
NSErrorUserInfoKey const PolyGlueErrorPhaseKey = @"PolyGluePhase";

namespace polyglue::objc {

NSError *Failures::error(const RuntimeError &failure) {
    NSMutableDictionary<NSErrorUserInfoKey, id> *info = [NSMutableDictionary dictionaryWithObject:@(failure.what()) forKey:NSLocalizedDescriptionKey];

    if (const auto &details = failure.details(); !details.empty()) {
        info[PolyGlueErrorOperationKey] = @(details.operation().c_str());
        info[PolyGlueErrorPhaseKey] = @(details.phase().c_str());
    }

    return [NSError errorWithDomain:PolyGlueErrorDomain code:static_cast<NSInteger>(failure.status()) userInfo:info];
}

BOOL Failures::report(const RuntimeError &failure, NSError *__autoreleasing *error) noexcept {
    if (error != nullptr) {
        *error = Failures::error(failure);
    }

    return NO;
}

RuntimeError Failures::provider(NSError *error, std::string_view operation) {
    if (error == nil) {
        return detail::Failure::make(Status::ProviderFailed, operation, "provider", "The implementation failed without an error");
    }

    NSString *reported = error.userInfo[PolyGlueErrorOperationKey];
    NSString *phase = error.userInfo[PolyGlueErrorPhaseKey];
    NSString *message = error.localizedDescription ?: @"";
    return detail::Failure::make(status(error), reported.length > 0 ? std::string_view(reported.UTF8String) : operation, phase.length > 0 ? phase.UTF8String : "provider", message.UTF8String);
}

RuntimeError Failures::current(std::string_view operation, std::string_view phase) noexcept {
    try {
        throw;
    } catch (NSException *exception) {
        NSString *message = exception.reason ?: exception.name;
        return detail::Failure::make(Status::ProviderFailed, operation, phase, message.UTF8String);
    } catch (...) {
        return detail::Failure::current(operation, phase);
    }
}

void Failures::refuse(std::string_view message) {
    throw detail::Failure::make(Status::InvalidArgument, "", "call", message);
}

void Failures::unavailable() {
    throw detail::Failure::make(Status::UnavailablePlatform, "", "provider", "This system does not have the operation");
}

// NotReady and DrainPending describe a wait and never the outcome of an operation, so the runtime refuses them as one.
Status Failures::status(NSError *error) {
    const auto code = error.code;
    const auto known = code > PolyGlueStatusOk && code <= PolyGlueStatusMissingBinary && code != PolyGlueStatusNotReady && code != PolyGlueStatusDrainPending;
    return known && [error.domain isEqualToString:PolyGlueErrorDomain] ? static_cast<Status>(code) : Status::ProviderFailed;
}

}  // namespace polyglue::objc
