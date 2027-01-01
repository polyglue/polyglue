#import "objc-stamp-consumer.h"

#import <polyglue/objc/error.h>
#import "objc-stamp-cases.h"
#import "pairs-access.h"
#import "pairs-badge.h"
#import "pairs-level.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcStampConsumer ()

@property(nonatomic, readonly) id<PairsStampPartner> partner;
@property(nonatomic, readonly) ObjcRecorder *recorder;

@end

@implementation ObjcStampConsumer

- (instancetype)initWithPartner:(id<PairsStampPartner>)partner recorder:(ObjcRecorder *)recorder {
    self = [super init];

    if (self != nil) {
        _partner = partner;
        _recorder = recorder;
    }

    return self;
}

- (void)verify {
    [self.recorder run:ObjcStampCases.dates
        next:^id(NSDateComponents *value) {
          return [self.partner nextDate:value error:NULL];
        }
        echo:^id(NSDateComponents *value) {
          return [self.partner echoDate:value error:NULL];
        }];
    [self.recorder run:ObjcStampCases.times
        next:^id(NSDateComponents *value) {
          return [self.partner nextTime:value error:NULL];
        }
        echo:^id(NSDateComponents *value) {
          return [self.partner echoTime:value error:NULL];
        }];
    [self.recorder run:ObjcStampCases.timestamps
        next:^id(NSDate *value) {
          return [self.partner nextTimestamp:value error:NULL];
        }
        echo:^id(NSDate *value) {
          return [self.partner echoTimestamp:value error:NULL];
        }];
    [self.recorder run:ObjcStampCases.durations
        next:^id(NSNumber *value) {
          NSTimeInterval result = 0;
          return [self.partner nextDuration:value.doubleValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          NSTimeInterval result = 0;
          return [self.partner echoDuration:value.doubleValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcStampCases.uuids
        next:^id(NSUUID *value) {
          return [self.partner nextUuid:value error:NULL];
        }
        echo:^id(NSUUID *value) {
          return [self.partner echoUuid:value error:NULL];
        }];
    [self.recorder run:ObjcStampCases.levels
        next:^id(NSNumber *value) {
          PairsLevel result = 0;
          return [self.partner nextLevel:(PairsLevel)value.intValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          PairsLevel result = 0;
          return [self.partner echoLevel:(PairsLevel)value.intValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcStampCases.accesses
        next:^id(NSNumber *value) {
          PairsAccess result = 0;
          return [self.partner nextAccess:(PairsAccess)value.unsignedIntValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          PairsAccess result = 0;
          return [self.partner echoAccess:(PairsAccess)value.unsignedIntValue result:&result error:NULL] ? @(result) : nil;
        }];

    [self verifyBadges];
    [self verifyRejections];
}

// Enums and flags travel as record fields and inside list elements.
- (void)verifyBadges {
    PairsBadge *low = ObjcStampCases.badges.values[0];
    PairsBadge *high = ObjcStampCases.badges.values[1];
    PairsBadge *next = [self.partner nextBadge:low error:NULL];
    NSArray<PairsBadge *> *reversed = [self.partner reversedBadges:@[ low, low, high ] error:NULL];
    const BOOL same = [next isEqual:high] && [reversed isEqualToArray:@[ high, low, low ]];
    [self.recorder require:same id:@"named-types.enum.members" usage:@"record-and-collection"];
    [self.recorder require:same id:@"named-types.flags.combined" usage:@"record-and-collection"];
}

// A date outside its range and an unknown enum value or flag never reach the provider, and a provider that returns one fails its call.
- (void)verifyRejections {
    const NSInteger sentDate = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [self.partner echoDate:ObjcStampCases.distantDate error:error] != nil;
    }];
    const NSInteger receivedDate = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [self.partner distantDateWithError:error] != nil;
    }];
    [self.recorder require:sentDate == PolyGlueStatusConversionFailed && receivedDate != PolyGlueStatusOk id:@"time-uuid.date.out-of-range" usage:@"invalid-values"];
    __block PairsLevel level = PairsLevelLow;
    const NSInteger sentLevel = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [self.partner echoLevel:(PairsLevel)99 result:&level error:error];
    }];
    const NSInteger receivedLevel = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [self.partner unknownLevelWithResult:&level error:error];
    }];
    [self.recorder require:sentLevel == PolyGlueStatusInvalidArgument && receivedLevel != PolyGlueStatusOk id:@"named-types.enum.unknown-value" usage:@"invalid-values"];
    __block PairsAccess access = 0;
    const NSInteger sentAccess = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [self.partner echoAccess:(PairsAccess)4 result:&access error:error];
    }];
    const NSInteger receivedAccess = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [self.partner unknownAccessWithResult:&access error:error];
    }];
    [self.recorder require:sentAccess == PolyGlueStatusInvalidArgument && receivedAccess != PolyGlueStatusOk id:@"named-types.flags.unknown-bits" usage:@"invalid-values"];
}

@end

NS_ASSUME_NONNULL_END
