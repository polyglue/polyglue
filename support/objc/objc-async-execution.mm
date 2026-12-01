#import <polyglue/objc-async-execution-private.h>

#include <atomic>

@implementation PolyGlueObjcAsyncExecution {
    polyglue_token storedCompletion;
    polyglue_token storedExecution;
    polyglue_contract_id storedContract;
    std::atomic<bool> storedClaimed;
    std::atomic<bool> storedFinished;
}

- (instancetype)initWithCompletion:(polyglue_token)completion execution:(polyglue_token)execution contract:(polyglue_contract_id)contract {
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

- (polyglue_token)completion {
    return storedCompletion;
}

- (BOOL)isCancelled {
    uint8_t cancelled = 0;
    const auto status = polyglue_async_execution_cancelled(storedExecution, &cancelled);
    return status != POLYGLUE_OK || cancelled != 0 ? YES : NO;
}

- (BOOL)claim {
    return storedClaimed.exchange(true) ? NO : YES;
}

- (void)finish {
    if (storedFinished.exchange(true)) {
        return;
    }

    (void)polyglue_async_execution_end(storedExecution);
    (void)polyglue_async_execution_release(storedExecution);
    (void)polyglue_async_completion_release(storedCompletion);
}

- (void)dealloc {
    // An implementation that drops its completion block without calling it still ends the operation, as a provider failure.
    if ([self claim]) {
        polyglue_async_payload payload{};
        (void)polyglue_async_complete(storedCompletion, storedContract, POLYGLUE_PROVIDER_FAILED, &payload);
    }

    [self finish];
}
@end
