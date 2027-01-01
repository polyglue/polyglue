#import "objc-stamp-partner.h"

#import "objc-stamp-cases.h"
#import "pairs-access.h"
#import "pairs-badge.h"
#import "pairs-level.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcStampPartner

- (nullable NSDateComponents *)nextDate:(NSDateComponents *)value error:(NSError *_Nullable *_Nullable)error {
    return [ObjcStampCases.dates follow:value error:error];
}

- (nullable NSDateComponents *)nextTime:(NSDateComponents *)value error:(NSError *_Nullable *_Nullable)error {
    return [ObjcStampCases.times follow:value error:error];
}

- (nullable NSDate *)nextTimestamp:(NSDate *)value error:(NSError *_Nullable *_Nullable)error {
    return [ObjcStampCases.timestamps follow:value error:error];
}

- (BOOL)nextDuration:(NSTimeInterval)value result:(NSTimeInterval *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcStampCases.durations follow:@(value) error:error];
    *result = next.doubleValue;
    return next != nil;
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

- (nullable NSDateComponents *)echoDate:(NSDateComponents *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSDateComponents *)echoTime:(NSDateComponents *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSDate *)echoTimestamp:(NSDate *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (BOOL)echoDuration:(NSTimeInterval)value result:(NSTimeInterval *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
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

// The year 9999 is the last one, so the day after it fails to cross.
- (nullable NSDateComponents *)distantDateWithError:(NSError *_Nullable *_Nullable)error {
    return ObjcStampCases.distantDate;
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
