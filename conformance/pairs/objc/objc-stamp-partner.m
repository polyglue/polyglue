#import "objc-stamp-partner.h"

#import "objc-failure.h"
#import "objc-stamp-cases.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcStampPartner

- (nullable PolyGlueDate *)nextDate:(PolyGlueDate *)value error:(NSError *_Nullable *_Nullable)error {
    return [ObjcStampCases.dates follow:value error:error];
}

- (nullable PolyGlueTimestamp *)nextTimestamp:(PolyGlueTimestamp *)value error:(NSError *_Nullable *_Nullable)error {
    return [ObjcStampCases.timestamps follow:value error:error];
}

- (nullable PolyGlueDuration *)nextDuration:(PolyGlueDuration *)value error:(NSError *_Nullable *_Nullable)error {
    return [ObjcStampCases.durations follow:value error:error];
}

- (nullable NSUUID *)nextUuid:(NSUUID *)value error:(NSError *_Nullable *_Nullable)error {
    return [ObjcStampCases.uuids follow:value error:error];
}

- (nullable PairsBadge *)nextBadge:(PairsBadge *)value error:(NSError *_Nullable *_Nullable)error {
    return [ObjcStampCases.badges follow:value error:error];
}

- (BOOL)nextLevel:(PairsLevel)value result:(PairsLevel *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcStampCases.levels follow:@(value) error:error];
    *result = (PairsLevel)next.intValue;
    return next != nil;
}

- (BOOL)nextAccess:(PairsAccess)value result:(PairsAccess *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcStampCases.accesses follow:@(value) error:error];
    *result = (PairsAccess)next.unsignedIntValue;
    return next != nil;
}

- (nullable NSArray<PairsBadge *> *)reversedBadges:(NSArray<PairsBadge *> *)value error:(NSError *_Nullable *_Nullable)error {
    return value.reverseObjectEnumerator.allObjects;
}

- (nullable PolyGlueDate *)echoDate:(PolyGlueDate *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PolyGlueTimestamp *)echoTimestamp:(PolyGlueTimestamp *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PolyGlueDuration *)echoDuration:(PolyGlueDuration *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSUUID *)echoUuid:(NSUUID *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (BOOL)echoLevel:(PairsLevel)value result:(PairsLevel *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (BOOL)echoAccess:(PairsAccess)value result:(PairsAccess *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

// The year 9999 is the last one, so the day after it has no PolyGlueDate.
- (nullable PolyGlueDate *)distantDateWithError:(NSError *_Nullable *_Nullable)error {
    PolyGlueDate *last = ObjcStampCases.dates.values[1];
    PolyGlueDate *distant = [PolyGlueDate dateWithDaysSinceEpoch:last.daysSinceEpoch + 1];

    if (distant == nil) {
        [ObjcFailure fail:@"Objective-C has no date after the year 9999" error:error];
    }

    return distant;
}

- (BOOL)unknownLevelWithResult:(PairsLevel *)result error:(NSError *_Nullable *_Nullable)error {
    *result = (PairsLevel)99;
    return YES;
}

- (BOOL)unknownAccessWithResult:(PairsAccess *)result error:(NSError *_Nullable *_Nullable)error {
    *result = (PairsAccess)4;
    return YES;
}

@end

NS_ASSUME_NONNULL_END
