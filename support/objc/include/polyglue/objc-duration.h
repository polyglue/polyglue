#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// An exact signed elapsed time in nanoseconds.
NS_SWIFT_NAME(ObjcDuration)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueDuration : NSObject <NSCopying>
@property (nonatomic, readonly) int64_t nanoseconds;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)durationWithNanoseconds:(int64_t)nanoseconds NS_SWIFT_NAME(init(nanoseconds:));
/// Rounds to the nearest nanosecond. Returns nil when the interval is not finite or outside the nanosecond range.
+ (nullable instancetype)durationWithTimeInterval:(NSTimeInterval)interval NS_SWIFT_NAME(init(timeInterval:));
/// The duration in seconds as a double, which is exact up to about 104 days.
- (NSTimeInterval)timeInterval;
@end

NS_ASSUME_NONNULL_END
