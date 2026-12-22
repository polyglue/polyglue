#import <polyglue/objc-async-execution-private.h>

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
        polyglue::abi::AsyncPayload payload{};
        (void)polyglue_async_complete(storedCompletion, storedContract, polyglue::Status::ProviderFailed, &payload, nullptr);
    }

    [self finish];
}
@end
