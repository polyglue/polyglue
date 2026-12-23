#import "objc-clerk.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcClerk {
    int32_t storedNumber;
}

- (instancetype)initWithNumber:(int32_t)number {
    self = [super init];

    if (self != nil) {
        storedNumber = number;
    }

    return self;
}

- (nullable NSString *)nameWithError:(NSError *_Nullable *_Nullable)error {
    return [NSString stringWithFormat:@"objc:%d", storedNumber];
}

@end

NS_ASSUME_NONNULL_END
