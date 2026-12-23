#import "objc-stamp-cases.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcStampCases

+ (ObjcTable<PolyGlueDate *> *)dates {
    return [[ObjcTable alloc] initWithIds:@[ @"time-uuid.date.calendar", @"time-uuid.date.timezone-independence" ] values:@[ [PolyGlueDate dateWithYear:2024 month:2 day:29], [PolyGlueDate dateWithYear:9999 month:12 day:31] ]];
}

+ (ObjcTable<PolyGlueTimestamp *> *)timestamps {
    return [[ObjcTable alloc] initWithIds:@[ @"time-uuid.timestamp.utc-instant", @"time-uuid.timestamp.precision" ] values:@[ [PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:1000000000000000], [PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:-1] ]];
}

+ (ObjcTable<PolyGlueDuration *> *)durations {
    return [[ObjcTable alloc] initWithIds:@[ @"time-uuid.duration.precision", @"time-uuid.duration.negative" ] values:@[ [PolyGlueDuration durationWithNanoseconds:172800000000001], [PolyGlueDuration durationWithNanoseconds:-1500000001] ]];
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

@end

NS_ASSUME_NONNULL_END
