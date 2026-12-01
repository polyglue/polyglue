#import <polyglue/objc-cancellation-private.h>

@implementation PolyGlueObjcAsyncCall {
    polyglue_token storedOperation;
}

- (instancetype)initWithOperation:(polyglue_token)operation {
    self = [super init];
    if (self != nil) {
        storedOperation = operation;
    }

    return self;
}

// The completion releases the operation, so a cancel after it finds a stale handle and does nothing.
- (void)cancel {
    (void)polyglue_async_cancel(storedOperation);
}

@end
