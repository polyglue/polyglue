#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// An exact UTC instant in microseconds since 1970-01-01T00:00:00Z, without leap seconds.
NS_SWIFT_NAME(ObjcTimestamp)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueTimestamp : NSObject <NSCopying>
@property (nonatomic, readonly) int64_t microsecondsSinceEpoch;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)timestampWithMicrosecondsSinceEpoch:(int64_t)microseconds NS_SWIFT_NAME(init(microsecondsSinceEpoch:));
/// Rounds down to a whole microsecond. Returns nil when the date is not finite or outside the microsecond range.
+ (nullable instancetype)timestampWithDate:(NSDate *)date NS_SWIFT_NAME(init(date:));
/// An NSDate holds seconds as a double, so an instant far from 1970 loses sub-microsecond precision.
- (NSDate *)date;
@end

NS_ASSUME_NONNULL_END
