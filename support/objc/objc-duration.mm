#import <polyglue/objc-duration.h>

#include <cmath>
#include <cstdint>

@implementation PolyGlueDuration {
    int64_t storedNanoseconds;
}

+ (instancetype)durationWithNanoseconds:(int64_t)nanoseconds {
    PolyGlueDuration *duration = [super new];
    duration->storedNanoseconds = nanoseconds;
    return duration;
}

+ (nullable instancetype)durationWithTimeInterval:(NSTimeInterval)interval {
    const double nanoseconds = std::round(interval * 1000000000.0);

    // A double at or above 2^63 does not fit an int64_t, and -2^63 is exactly representable.
    if (!std::isfinite(nanoseconds) || nanoseconds < -9223372036854775808.0 || nanoseconds >= 9223372036854775808.0) {
        return nil;
    }

    return [self durationWithNanoseconds:static_cast<int64_t>(nanoseconds)];
}

- (int64_t)nanoseconds {
    return storedNanoseconds;
}

- (NSTimeInterval)timeInterval {
    const int64_t seconds = storedNanoseconds / 1000000000;
    const int64_t remainder = storedNanoseconds % 1000000000;
    return static_cast<double>(seconds) + static_cast<double>(remainder) / 1000000000.0;
}

- (id)copyWithZone:(nullable NSZone *)zone {
    (void)zone;
    return self;
}

- (BOOL)isEqual:(id)object {
    return self == object || ([object isKindOfClass:[PolyGlueDuration class]] && ((PolyGlueDuration *)object)->storedNanoseconds == storedNanoseconds);
}

- (NSUInteger)hash {
    return static_cast<NSUInteger>(storedNanoseconds);
}

- (NSString *)description {
    return [NSString stringWithFormat:@"%lld ns", static_cast<long long>(storedNanoseconds)];
}

@end
