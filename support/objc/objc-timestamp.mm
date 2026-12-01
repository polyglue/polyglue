#import <polyglue/objc-timestamp.h>

#include <cmath>
#include <cstdint>

@implementation PolyGlueTimestamp {
    int64_t storedMicroseconds;
}

+ (instancetype)timestampWithMicrosecondsSinceEpoch:(int64_t)microseconds {
    PolyGlueTimestamp *timestamp = [super new];
    timestamp->storedMicroseconds = microseconds;
    return timestamp;
}

+ (nullable instancetype)timestampWithDate:(NSDate *)date {
    const double microseconds = std::floor(date.timeIntervalSince1970 * 1000000.0);

    // A double at or above 2^63 does not fit an int64_t, and -2^63 is exactly representable.
    if (!std::isfinite(microseconds) || microseconds < -9223372036854775808.0 || microseconds >= 9223372036854775808.0) {
        return nil;
    }

    return [self timestampWithMicrosecondsSinceEpoch:static_cast<int64_t>(microseconds)];
}

- (int64_t)microsecondsSinceEpoch {
    return storedMicroseconds;
}

- (NSDate *)date {
    const int64_t seconds = storedMicroseconds / 1000000;
    const int64_t remainder = storedMicroseconds % 1000000;
    return [NSDate dateWithTimeIntervalSince1970:static_cast<double>(seconds) + static_cast<double>(remainder) / 1000000.0];
}

- (id)copyWithZone:(nullable NSZone *)zone {
    (void)zone;
    return self;
}

- (BOOL)isEqual:(id)object {
    return self == object || ([object isKindOfClass:[PolyGlueTimestamp class]] && ((PolyGlueTimestamp *)object)->storedMicroseconds == storedMicroseconds);
}

- (NSUInteger)hash {
    return static_cast<NSUInteger>(storedMicroseconds);
}

- (NSString *)description {
    return [NSString stringWithFormat:@"%lld µs since 1970-01-01T00:00:00Z", static_cast<long long>(storedMicroseconds)];
}

@end
