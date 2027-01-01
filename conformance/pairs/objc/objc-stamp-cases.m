#import "objc-stamp-cases.h"

#import "pairs-access.h"
#import "pairs-level.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcStampCases

+ (ObjcTable<NSDateComponents *> *)dates {
    return [[ObjcTable alloc] initWithIds:@[ @"time-uuid.date.calendar", @"time-uuid.date.timezone-independence" ] values:@[ [self dateWithYear:2024 month:2 day:29], [self dateWithYear:9999 month:12 day:31] ]];
}

+ (ObjcTable<NSDateComponents *> *)times {
    return [[ObjcTable alloc] initWithIds:@[ @"time-uuid.time.time-of-day", @"time-uuid.time.end-of-day" ] values:@[ [self timeWithHour:9 minute:30 second:0 nanosecond:0], [self timeWithHour:23 minute:59 second:59 nanosecond:999999000] ]];
}

+ (ObjcTable<NSDate *> *)timestamps {
    return [[ObjcTable alloc] initWithIds:@[ @"time-uuid.timestamp.utc-instant", @"time-uuid.timestamp.precision" ] values:@[ [NSDate dateWithTimeIntervalSince1970:1000000000], [NSDate dateWithTimeIntervalSince1970:-0.001] ]];
}

+ (ObjcTable<NSNumber *> *)durations {
    return [[ObjcTable alloc] initWithIds:@[ @"time-uuid.duration.precision", @"time-uuid.duration.negative" ] values:@[ @172800.000001, @-1.500001 ]];
}

+ (ObjcTable<NSUUID *> *)uuids {
    return [[ObjcTable alloc] initWithIds:@[ @"", @"time-uuid.uuid.canonical-bytes" ] values:@[ [[NSUUID alloc] initWithUUIDString:@"ffeeddcc-bbaa-4988-8766-554433221100"], [[NSUUID alloc] initWithUUIDString:@"00112233-4455-4677-8899-aabbccddeeff"] ]];
}

+ (ObjcTable<NSNumber *> *)levels {
    return [[ObjcTable alloc] initWithIds:@[ @"", @"", @"named-types.enum.members" ] values:@[ @(PairsLevelLow), @(PairsLevelMiddle), @(PairsLevelHigh) ]];
}

+ (ObjcTable<NSNumber *> *)accesses {
    return [[ObjcTable alloc] initWithIds:@[ @"", @"", @"named-types.flags.combined" ] values:@[ @0u, @(PairsAccessBack), @(PairsAccessFront | PairsAccessRoof) ]];
}

+ (ObjcTable<PairsBadge *> *)badges {
    PairsBadge *low = [[PairsBadge alloc] initWithLevel:PairsLevelLow access:PairsAccessFront | PairsAccessRoof];
    PairsBadge *high = [[PairsBadge alloc] initWithLevel:PairsLevelHigh access:0];
    return [[ObjcTable alloc] initWithIds:@[ @"", @"" ] values:@[ low, high ]];
}

+ (NSDateComponents *)distantDate {
    return [self dateWithYear:10000 month:1 day:1];
}

+ (NSDateComponents *)dateWithYear:(NSInteger)year month:(NSInteger)month day:(NSInteger)day {
    NSDateComponents *date = [[NSDateComponents alloc] init];
    date.year = year;
    date.month = month;
    date.day = day;
    return date;
}

+ (NSDateComponents *)timeWithHour:(NSInteger)hour minute:(NSInteger)minute second:(NSInteger)second nanosecond:(NSInteger)nanosecond {
    NSDateComponents *time = [[NSDateComponents alloc] init];
    time.hour = hour;
    time.minute = minute;
    time.second = second;
    time.nanosecond = nanosecond;
    return time;
}

@end

NS_ASSUME_NONNULL_END
