#import "objc-table.h"

#include <math.h>
#include <string.h>

#import "objc-failure.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcTable

- (instancetype)initWithIds:(NSArray<NSString *> *)ids values:(NSArray *)values {
    self = [super init];

    if (self != nil) {
        _ids = [ids copy];
        _values = [values copy];
    }

    return self;
}

+ (BOOL)value:(nullable id)left isSame:(nullable id)right {
    if (![left isKindOfClass:NSNumber.class] || ![right isKindOfClass:NSNumber.class] || !CFNumberIsFloatType((__bridge CFNumberRef)left)) {
        return left == right || [left isEqual:right];
    }

    const double first = [left doubleValue];
    const double second = [right doubleValue];
    return (isnan(first) && isnan(second)) || memcmp(&first, &second, sizeof(first)) == 0;
}

- (nullable id)follow:(id)value error:(NSError *_Nullable *_Nullable)error {
    for (NSUInteger index = 0; index < self.values.count; ++index) {
        if ([ObjcTable value:self.values[index] isSame:value]) {
            return self.values[(index + 1) % self.values.count];
        }
    }

    [ObjcFailure fail:@"Objective-C received a value that is not a case" error:error];
    return nil;
}

@end

NS_ASSUME_NONNULL_END
