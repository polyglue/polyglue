#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// A calendar date in the proleptic Gregorian calendar, from 0001-01-01 to 9999-12-31, with no time and no time zone.
NS_SWIFT_NAME(ObjcDate)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueDate : NSObject <NSCopying>
/// Days since 1970-01-01. Earlier dates are negative.
@property (nonatomic, readonly) int64_t daysSinceEpoch;
@property (nonatomic, readonly) NSInteger year;
@property (nonatomic, readonly) NSInteger month;
@property (nonatomic, readonly) NSInteger day;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// Returns nil when the year, month and day do not name a date in the supported range.
+ (nullable instancetype)dateWithYear:(NSInteger)year month:(NSInteger)month day:(NSInteger)day NS_SWIFT_NAME(init(year:month:day:));
/// Returns nil when the day count is outside the supported range.
+ (nullable instancetype)dateWithDaysSinceEpoch:(int64_t)days NS_SWIFT_NAME(init(daysSinceEpoch:));
/// Reads the year, month and day of the components, ignoring their calendar and time zone.
+ (nullable instancetype)dateWithDateComponents:(NSDateComponents *)components NS_SWIFT_NAME(init(dateComponents:));
/// The year, month and day in the Gregorian calendar.
- (NSDateComponents *)dateComponents;
@end

NS_ASSUME_NONNULL_END
