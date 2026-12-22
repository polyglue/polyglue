#import <polyglue/objc-cancellation-private.h>

@implementation PolyGlueObjcAsyncCall {
    polyglue::abi::Token storedOperation;
}

- (instancetype)initWithOperation:(polyglue::abi::Token)operation {
    self = [super init];
    if (self != nil) {
        storedOperation = operation;
    }

    return self;
}

// The completion releases the operation, so a cancel after it finds a stale handle and does nothing.
- (void)cancel {
    (void)polyglue_async_cancel(storedOperation, nullptr);
}

@end
