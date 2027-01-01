#include <polyglue/objc/operation.hpp>

@implementation PolyGlueAsyncCall {
    std::function<void()> storedCancel;
}

- (instancetype)initWithCancel:(std::function<void()>)cancel {
    self = [super init];

    if (self != nil) {
        storedCancel = std::move(cancel);
    }

    return self;
}

- (void)cancel {
    storedCancel();
}

@end
