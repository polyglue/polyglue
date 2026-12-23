#import <polyglue/objc-async-execution-private.h>
#import <polyglue/objc-bridge-private.h>

#include <atomic>

@implementation PolyGlueObjcAsyncExecution {
    polyglue::abi::Token storedCompletion;
    polyglue::abi::Token storedExecution;
    polyglue::abi::ContractId storedContract;
    std::atomic<bool> storedClaimed;
    std::atomic<bool> storedFinished;
}

- (instancetype)initWithCompletion:(polyglue::abi::Token)completion execution:(polyglue::abi::Token)execution contract:(polyglue::abi::ContractId)contract {
    self = [super init];
    if (self != nil) {
        storedCompletion = completion;
        storedExecution = execution;
        storedContract = contract;
        storedClaimed = false;
        storedFinished = false;
    }

    return self;
}

- (polyglue::abi::Token)completion {
    return storedCompletion;
}

- (BOOL)isCancelled {
    uint8_t cancelled = 0;
    const auto status = polyglue_async_execution_cancelled(storedExecution, &cancelled, nullptr);
    return status != polyglue::Status::Ok || cancelled != 0 ? YES : NO;
}

- (BOOL)claim {
    return storedClaimed.exchange(true) ? NO : YES;
}

- (void)failWithStatus:(polyglue::Status)status {
    polyglue::abi::AsyncPayload payload{};
    (void)polyglue_async_complete(storedCompletion, storedContract, status, &payload, nullptr);
}

// A value that could not cross has no error of its own, so the name of its status explains it.
- (void)failWithStatus:(polyglue::Status)status operation:(const char *)operation {
    polyglue::abi::ErrorDetails *details = nullptr;
    polyglue_error_details_publish(&details, status, polyglue_error_text(operation), polyglue_error_text("provider"), polyglue_error_text(polyglue_status_name(status)));
    [self failWithStatus:status details:details];
}

- (void)failWithError:(NSError *_Nullable)error operation:(const char *)operation {
    polyglue::abi::ErrorDetails *details = nullptr;
    const auto status = polyglue::ObjcBridge::providerFailure(error, &details, operation);
    [self failWithStatus:status details:details];
}

- (void)failWithException:(NSException *)exception operation:(const char *)operation {
    polyglue::abi::ErrorDetails *details = nullptr;
    const auto status = polyglue::ObjcBridge::exceptionFailure(exception, &details, operation);
    [self failWithStatus:status details:details];
}

// The runtime takes the details in every case. Without memory for them the operation still fails with its status.
- (void)failWithStatus:(polyglue::Status)status details:(polyglue::abi::ErrorDetails *_Nullable)details {
    if (details == nullptr) {
        [self failWithStatus:status];
        return;
    }

    (void)polyglue_async_fail(storedCompletion, storedContract, details, nullptr);
}

- (void)finish {
    if (storedFinished.exchange(true)) {
        return;
    }

    (void)polyglue_async_execution_end(storedExecution, nullptr);
    (void)polyglue_async_execution_release(storedExecution, nullptr);
    (void)polyglue_async_completion_release(storedCompletion, nullptr);
}

- (void)dealloc {
    // An implementation that drops its completion block without calling it still ends the operation, as a provider failure.
    if ([self claim]) {
        [self failWithStatus:polyglue::Status::ProviderFailed];
    }

    [self finish];
}
@end
