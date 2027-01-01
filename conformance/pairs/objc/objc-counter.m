#import "objc-counter.h"

#include <stdatomic.h>

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcCounter {
    NSString *storedLabel;
    _Atomic int32_t storedTotal;
}

- (instancetype)initWithLabel:(NSString *)label start:(int32_t)start {
    self = [super init];

    if (self != nil) {
        storedLabel = [label copy];
        atomic_init(&storedTotal, start);
    }

    return self;
}

- (int32_t)total {
    return atomic_load(&storedTotal);
}

- (nullable NSString *)labelWithError:(NSError *_Nullable *_Nullable)error {
    return storedLabel;
}

- (BOOL)add:(int32_t)amount result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    *result = atomic_fetch_add(&storedTotal, amount) + amount;
    return YES;
}

@end

NS_ASSUME_NONNULL_END
