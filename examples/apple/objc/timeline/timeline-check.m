#import <polyglue/objc/data.h>
#import <polyglue/objc/error.h>
#import <polyglue/objc/result.h>
#import <polyglue/objc/service-registry.h>
#import <polyglue/objc/stream.h>
#import <polyglue/objc/weak-ref.h>
#import "timeline-admission.h"
#import "timeline-agenda.h"
#import "timeline-crowd.h"
#import "timeline-entry.h"
#import "timeline-event.h"
#import "timeline-flag.h"
#import "timeline-host.h"
#import "timeline-mark.h"
#import "timeline-mood.h"
#import "timeline-pass.h"
#import "timeline-point.h"
#import "timeline-proof.h"
#import "timeline-reading.h"
#import "timeline-sheet.h"
#import "timeline-shift.h"
#import "timeline-timeline.h"
#import "timeline-verdict.h"
#import "timeline-voucher.h"
#import "timeline-watch.h"
#import "objc-timeline-guest.h"
#import "objc-timeline-retoucher.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

static NSDateComponents *date(NSInteger year, NSInteger month, NSInteger day) {
    NSDateComponents *value = [[NSDateComponents alloc] init];
    value.year = year;
    value.month = month;
    value.day = day;
    return value;
}

static NSDateComponents *timeOfDay(NSInteger hour, NSInteger minute, NSInteger second, NSInteger nanosecond) {
    NSDateComponents *value = [[NSDateComponents alloc] init];
    value.hour = hour;
    value.minute = minute;
    value.second = second;
    value.nanosecond = nanosecond;
    return value;
}

// The date of a count of microseconds since 1970, rounded to a double only once.
static NSDate *instant(int64_t microseconds) {
    return [NSDate dateWithTimeIntervalSinceReferenceDate:(double)(microseconds - INT64_C(978307200000000)) / 1000000.0];
}

// Reads one item of a stream, waiting up to ten seconds for its completion.
static id nextItem(PolyGlueStream *stream, NSError **error) {
    __block id item = nil;
    __block NSError *failure = nil;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    [stream nextWithCompletion:^(id value, NSError *nextError) {
      item = value;
      failure = nextError;
      dispatch_semaphore_signal(done);
    }];
    CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
    *error = failure;
    return item;
}

static void checkVariants(TimelineTimeline *timeline) {
    NSError *error = nil;
    TimelinePoint *point = [[TimelinePoint alloc] initWithX:1.5 y:-2.0];

    TimelineHost *ana = [timeline invite:@"Ana" error:&error];
    TimelineAdmission *seated = [timeline admit:[TimelineAdmission invited:ana] error:&error];
    CHECK(seated.tag == TimelineAdmissionTagSeated && seated.seated.seat == 7 && [[seated.seated.host nameWithError:&error] isEqualToString:@"Ana"]);
    TimelineAdmission *invited = [timeline admit:seated error:&error];
    TimelineAdmission *made = [timeline admit:[TimelineAdmission open] error:&error];
    CHECK(invited.tag == TimelineAdmissionTagInvited && [[invited.invited nameWithError:&error] isEqualToString:@"Ana"] && [[made.invited nameWithError:&error] isEqualToString:@"Bia"]);
    CHECK([[[timeline admit:[TimelineAdmission invited:[timeline invite:@"Rui" error:&error]] error:&error].seated.host nameWithError:&error] isEqualToString:@"Rui"]);

    TimelineAdmission *plus = [timeline admit:[TimelineAdmission group:@[ana, [timeline invite:@"Lia" error:&error]]] error:&error];
    TimelineAdmission *group = [timeline admit:plus error:&error];
    TimelineAdmission *alone = [timeline admit:[TimelineAdmission plus:nil] error:&error];
    TimelineAdmission *nobody = [timeline admit:[TimelineAdmission group:@[]] error:&error];
    CHECK(plus.tag == TimelineAdmissionTagPlus && [[plus.plus nameWithError:&error] isEqualToString:@"Lia"] && group.group.count == 2 && [[group.group[1] nameWithError:&error] isEqualToString:@"Bia"]);
    CHECK(alone.group.count == 1 && nobody.tag == TimelineAdmissionTagPlus && nobody.plus == nil);
    TimelineAdmission *tiers = [timeline admit:[TimelineAdmission board:@{@"front": ana}] error:&error];
    TimelineAdmission *board = [timeline admit:[TimelineAdmission tiers:@[@[ana], @[[timeline invite:@"Ola" error:&error]]]] error:&error];
    CHECK(tiers.tag == TimelineAdmissionTagTiers && [[tiers.tiers[0][0] nameWithError:&error] isEqualToString:@"Ana"] && board.board.count == 2 && [[board.board[@"1"] nameWithError:&error] isEqualToString:@"Ola"]);
    TimelineAdmission *picked = [timeline admit:[TimelineAdmission pick:[PolyGlueResult success:ana]] error:&error];
    TimelineAdmission *refused = [timeline admit:[TimelineAdmission pick:[PolyGlueResult failure:@"late"]] error:&error];
    CHECK(picked.pick.isSuccess && [[picked.pick.value nameWithError:&error] isEqualToString:@"Ana"] && refused.pick != nil && !refused.pick.isSuccess && [refused.pick.error isEqualToString:@"late in C++"]);
    const uint8_t blobBytes[] = {5, 6};
    NSData *blobData = [NSData dataWithBytes:blobBytes length:sizeof(blobBytes)];
    TimelineAdmission *blob = [timeline admit:[TimelineAdmission blob:[PolyGlueData dataWithBytesOfData:blobData error:&error]] error:&error];
    CHECK(blob.blob != nil && [[blob.blob bytesWithError:&error] isEqualToData:blobData]);

    TimelineEntry *count = [timeline echo:[TimelineEntry count:41] error:&error];
    CHECK(count.tag == TimelineEntryTagCount && count.count == 42 && count.note == nil && count.spot == nil);
    CHECK([[timeline echo:[TimelineEntry ratio:-0.75] error:&error] isEqual:[TimelineEntry ratio:-1.5]]);
    CHECK([[timeline echo:[TimelineEntry note:@"Olá"] error:&error].note isEqualToString:@"Olá!"]);
    CHECK([[timeline echo:[TimelineEntry spot:point] error:&error] isEqual:[TimelineEntry spot:[[TimelinePoint alloc] initWithX:-2.0 y:1.5]]]);
    CHECK([timeline echo:[TimelineEntry feeling:TimelineMoodCalm] error:&error].feeling == TimelineMoodBusy);
    CHECK([[timeline echo:[TimelineEntry maybe:@7] error:&error].maybe isEqualToNumber:@8]);

    TimelineEntry *absent = [timeline echo:[TimelineEntry maybe:nil] error:&error];
    CHECK(absent.tag == TimelineEntryTagMaybe && absent.maybe == nil);
    CHECK([[timeline echo:[TimelineEntry blank] error:&error] isEqual:[TimelineEntry count:0]]);
    CHECK(![[TimelineEntry count:1] isEqual:[TimelineEntry maybe:@1]]);
    CHECK([TimelineEntry note:@"a"].hash == [TimelineEntry note:@"a"].hash);

    TimelineFlag *level = [timeline flip:[TimelineFlag off] error:&error];
    CHECK(level.tag == TimelineFlagTagLevel && level.level == 1);
    TimelineFlag *weight = [timeline flip:[TimelineFlag level:3] error:&error];
    CHECK(weight.tag == TimelineFlagTagWeight && weight.weight == 1.5f && weight.level == 0);
    CHECK([[timeline flip:weight error:&error] isEqual:[TimelineFlag off]]);

    TimelineEntry *result = nil;
    CHECK([timeline maybe:nil result:&result error:&error] && [result.note isEqualToString:@"none"]);
    CHECK([timeline maybe:[TimelineEntry blank] result:&result error:&error] && result == nil);
    CHECK([timeline maybe:[TimelineEntry count:1] result:&result error:&error] && result.count == 2);
    CHECK(error == nil);

}

static void checkDates(TimelineTimeline *timeline) {
    NSError *error = nil;
    const uint8_t stamp[] = {0, 127, 255};
    const uint8_t seal[] = {1, 2};
    TimelineVoucher *voucher = [[TimelineVoucher alloc] initWithCode:@"spring"];
    CHECK([voucher.day isEqual:date(2028, 2, 29)] && [voucher.opens isEqualToDate:instant(-1)] && voucher.lasts == 5400);
    CHECK([voucher.stamp isEqualToData:[NSData dataWithBytes:stamp length:3]] && [voucher.seal isEqualToData:[NSData dataWithBytes:seal length:2]]);
    CHECK([voucher.expires isEqualToDate:instant(253402300799999999)] && voucher.grace.doubleValue == -9223372036.854775808);

    CHECK([[timeline nextDay:date(1969, 12, 31) error:&error] isEqual:date(1970, 1, 1)]);
    CHECK([[timeline nextDay:date(2024, 2, 28) error:&error] isEqual:date(2024, 2, 29)]);
    CHECK([[timeline nextDay:date(1600, 2, 29) error:&error] isEqual:date(1600, 3, 1)]);
    CHECK([[timeline nextDay:date(1, 1, 1) error:&error] isEqual:date(1, 1, 2)]);

    // Only the year, month and day count, so the calendar, the time zone and the hour of the components never move the day.
    NSDateComponents *late = date(2026, 12, 24);
    late.calendar = [NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian];
    late.timeZone = [NSTimeZone timeZoneForSecondsFromGMT:-11 * 3600];
    late.hour = 23;
    CHECK([[timeline nextDay:late error:&error] isEqual:date(2026, 12, 25)] && error == nil);

    // C++ steps past 9999-12-31, so the result is outside the range a date may cross.
    CHECK([timeline nextDay:date(9999, 12, 31) error:&error] == nil && error.code == PolyGlueStatusInvalidDescriptor);

    NSArray<NSDateComponents *> *refused = @[date(2023, 2, 29), date(0, 12, 31), date(10000, 1, 1), date(2026, 13, 1), date(2026, 0, 1), date(2026, 1, 0), date(2026, 1, 32), date(2026, NSDateComponentUndefined, 1), date(NSDateComponentUndefined, 1, 1), date(2026, 1, NSDateComponentUndefined), date(65537 + 2026, 1, 1)];

    for (NSDateComponents *components in refused) {
        error = nil;
        CHECK([timeline nextDay:components error:&error] == nil && error.code == PolyGlueStatusConversionFailed);
    }
}

// A time of day needs its hour, and a finer nanosecond is floored to its microsecond.
static void checkTimes(TimelineTimeline *timeline) {
    NSError *error = nil;
    CHECK([[timeline snooze:timeOfDay(9, 30, 0, 0) by:900 error:&error] isEqual:timeOfDay(9, 45, 0, 0)]);
    CHECK([[timeline snooze:timeOfDay(23, 59, 59, 999999999) by:0 error:&error] isEqual:timeOfDay(23, 59, 59, 999999000)]);
    CHECK([[timeline snooze:timeOfDay(23, 59, 59, 999999000) by:0.000001 error:&error] isEqual:timeOfDay(0, 0, 0, 0)]);
    NSDateComponents *noon = [[NSDateComponents alloc] init];
    noon.hour = 12;
    CHECK([[timeline snooze:noon by:0 error:&error] isEqual:timeOfDay(12, 0, 0, 0)] && error == nil);

    NSArray<NSDateComponents *> *refused = @[date(2026, 1, 1), timeOfDay(24, 0, 0, 0), timeOfDay(-1, 0, 0, 0), timeOfDay(0, 60, 0, 0), timeOfDay(0, 0, 60, 0), timeOfDay(0, 0, 0, 1000000000), timeOfDay(0, 0, 0, -1), timeOfDay(NSDateComponentUndefined, 30, 0, 0)];

    for (NSDateComponents *components in refused) {
        error = nil;
        CHECK([timeline snooze:components by:0 error:&error] == nil && error.code == PolyGlueStatusConversionFailed);
    }
}

static void checkInstants(TimelineTimeline *timeline) {
    NSError *error = nil;

    // An NSDate that holds a finer instant than a microsecond crosses as the nearest one.
    CHECK([[timeline shift:[NSDate dateWithTimeIntervalSince1970:-0.0000018] by:0 error:&error] isEqualToDate:instant(-2)]);
    CHECK([[timeline shift:[NSDate dateWithTimeIntervalSince1970:-0.0000012] by:0 error:&error] isEqualToDate:instant(-1)]);
    CHECK([timeline shift:[NSDate dateWithTimeIntervalSince1970:1.25] by:0 error:&error].timeIntervalSince1970 == 1.25);
    CHECK([[timeline shift:instant(-1) by:-0.0000015 error:&error] isEqualToDate:instant(-3)]);
    NSDate *current = [NSDate date];
    CHECK(fabs([[timeline shift:current by:0 error:&error] timeIntervalSinceDate:current]) < 0.000001);

    // An NSDate holds a double, and an instant from 1859 to 2143 survives a trip through it.
    for (int64_t microseconds = -3500000000000000; microseconds < 5450000000000000; microseconds += 791900000123) {
        NSTimeInterval passed = 0;
        CHECK([timeline span:instant(microseconds) to:instant(microseconds + 1) result:&passed error:&error] && passed == 0.000001);
        CHECK([[timeline shift:instant(microseconds) by:0 error:&error] isEqualToDate:instant(microseconds)]);
    }

    NSTimeInterval passed = 0;
    CHECK([timeline span:instant(-1) to:instant(0) result:&passed error:&error] && passed == 0.000001);
    CHECK([timeline span:instant(0) to:instant(1500000) result:&passed error:&error] && passed == 1.5);
    CHECK([[timeline shift:[NSDate distantFuture] by:0 error:&error] isEqualToDate:[NSDate distantFuture]] && [[timeline shift:[NSDate distantPast] by:0 error:&error] isEqualToDate:[NSDate distantPast]]);
    CHECK(error == nil);

    for (NSNumber *seconds in @[@1e300, @(-1e13), @9.3e12, @(-9.3e12), @(NAN), @(INFINITY)]) {
        error = nil;
        CHECK([timeline shift:[NSDate dateWithTimeIntervalSinceReferenceDate:seconds.doubleValue] by:0 error:&error] == nil && error.code == PolyGlueStatusConversionFailed);
    }

    // A uuid keeps its 16 network-order bytes in both directions, and an invalid text form never becomes an NSUUID.
    error = nil;
    NSUUID *low = [[NSUUID alloc] initWithUUIDString:@"00000000-0000-4000-8000-0000000000ff"];
    NSUUID *high = [[NSUUID alloc] initWithUUIDString:@"FF000000-0000-4000-8000-000000000001"];
    CHECK([[timeline newest:[NSSet setWithObjects:low, high, nil] latest:low error:&error] isEqual:high] && error == nil);
    CHECK([[NSUUID alloc] initWithUUIDString:@"ff000000-0000-4000-8000-00000000000g"] == nil);
}

// A duration is a number of seconds, rounded to the nearest nanosecond.
static void checkDurations(TimelineTimeline *timeline) {
    NSError *error = nil;
    NSNumber *doubled = @1;
    CHECK([timeline twice:@1.5 result:&doubled error:&error] && doubled.doubleValue == 3);
    CHECK([timeline twice:@(-0.000000002) result:&doubled error:&error] && doubled.doubleValue == -0.000000004);
    CHECK([timeline twice:@0.0000000014 result:&doubled error:&error] && doubled.doubleValue == 0.000000002);
    CHECK([timeline twice:@(86400.000000001) result:&doubled error:&error] && doubled.doubleValue == 172800.000000002);
    CHECK([timeline twice:nil result:&doubled error:&error] && doubled == nil && error == nil);

    for (NSNumber *seconds in @[@1e19, @9223372037.0, @(-9223372037.0), @(NAN), @(-INFINITY)]) {
        error = nil;
        CHECK(![timeline twice:seconds result:&doubled error:&error] && error.code == PolyGlueStatusConversionFailed);
        error = nil;
        CHECK([timeline shift:instant(0) by:seconds.doubleValue error:&error] == nil && error.code == PolyGlueStatusConversionFailed);
    }

    error = nil;
    PolyGlueResult *paused = [timeline pause:timeOfDay(22, 0, 0, 0) by:3600 error:&error];
    PolyGlueResult *passed = [timeline pause:timeOfDay(22, 0, 0, 0) by:7201.5 error:&error];
    CHECK(paused.isSuccess && [paused.value isEqual:@3600] && [paused isEqual:[PolyGlueResult success:@3600]] && paused.hash == [PolyGlueResult success:@3600].hash);
    CHECK(!passed.isSuccess && [passed.error isEqual:timeOfDay(0, 0, 1, 500000000)] && [passed isEqual:[PolyGlueResult failure:timeOfDay(0, 0, 1, 500000000)]]);

    // Times and durations cross callbacks and an Objective-C implementation, and a value C++ cannot hold fails the call there.
    NSTimeInterval rung = 0;
    const BOOL answered = [timeline ring:^BOOL(NSDateComponents *at, NSTimeInterval after, NSTimeInterval *result, NSError *_Nullable *_Nullable alarmError) {
        (void)alarmError;
        *result = at.hour * 3600 + at.minute * 60 + after;
        return YES;
    } at:timeOfDay(1, 1, 0, 0) after:0.5 result:&rung error:&error];
    CHECK(answered && rung == 3660.5 && error == nil);
    CHECK([[timeline follow:[ObjcTimelineGuest new] at:timeOfDay(7, 5, 0, 0) error:&error] isEqual:timeOfDay(7, 5, 7, 1000)] && error == nil);

    for (NSDateComponents *at in @[timeOfDay(7, 5, 9, 0), timeOfDay(0, 0, 0, 0)]) {
        error = nil;
        CHECK([timeline follow:[ObjcTimelineGuest new] at:at error:&error] == nil && error.code == PolyGlueStatusConversionFailed);
    }

    // An async operation takes and returns a duration, and a refused argument never starts it.
    __block NSTimeInterval left = 0;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    [timeline remaining:timeOfDay(0, 0, 1, 0) limit:2.5 completion:^(NSTimeInterval result, NSError *_Nullable remainingError) {
        left = remainingError == nil ? result : -1;
        dispatch_semaphore_signal(done);
    }];
    CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && left == 1.5);
    __block NSError *refused = nil;
    [timeline remaining:timeOfDay(24, 0, 0, 0) limit:2.5 completion:^(NSTimeInterval result, NSError *_Nullable remainingError) {
        refused = result == 0 ? remainingError : nil;
        dispatch_semaphore_signal(done);
    }];
    CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && refused.code == PolyGlueStatusConversionFailed);

    // A stream sends its durations as numbers.
    NSMutableArray<NSNumber *> *laps = [NSMutableArray array];
    error = nil;
    PolyGlueStream<NSNumber *> *stream = [timeline laps:1.25 count:3 error:&error];

    for (NSNumber *lap = nextItem(stream, &error); lap != nil; lap = nextItem(stream, &error)) {
        [laps addObject:lap];
    }

    CHECK(error == nil && [laps isEqualToArray:@[@1.25, @2.5, @3.75]]);
}

static TimelineShift *shift(NSDateComponents *start, NSNumber *pause, NSDateComponents *closed) {
    return [[TimelineShift alloc] initWithStart:start worked:0 pauses:@[pause, [NSNull null]] handovers:@[[NSNull null], start] limits:@{@"night": pause} closed:@{@"winter": @[closed]} quota:@[@1, @65535]];
}

// Records and variants keep times at any depth and compare them by the values their type has.
static void checkShifts(TimelineTimeline *timeline) {
    NSError *error = nil;
    TimelineShift *first = shift(timeOfDay(8, 0, 0, 0), @1.5, date(2026, 12, 25));
    TimelineShift *copied = [timeline echoShift:first error:&error];
    CHECK(error == nil && [copied isEqual:first] && copied.hash == first.hash && [copied.start isEqual:timeOfDay(8, 0, 0, 0)] && copied.pauses[1] == [NSNull null]);
    CHECK([copied.closed[@"winter"][0] isEqual:date(2026, 12, 25)] && [copied.limits isEqualToDictionary:@{@"night": @1.5}] && [copied.quota isEqualToArray:@[@1, @65535]]);

    TimelineShift *standard = [[TimelineShift alloc] initWithWorked:0 pauses:@[] handovers:@[] limits:@{} closed:@{}];
    CHECK([standard.start isEqual:timeOfDay(9, 30, 0, 1000)] && [[timeline echoShift:standard error:&error] isEqual:standard]);

    // A missing minute is zero, both zeros are the same duration, and the time zone of a date says nothing.
    NSDateComponents *eight = [[NSDateComponents alloc] init];
    eight.hour = 8;
    NSDateComponents *zoned = date(2026, 12, 25);
    zoned.timeZone = [NSTimeZone timeZoneForSecondsFromGMT:0];
    TimelineShift *same = shift(eight, @1.5, zoned);
    CHECK([same isEqual:first] && same.hash == first.hash);
    CHECK([shift(eight, @0.0, zoned) isEqual:shift(eight, @(-0.0), zoned)]);
    CHECK(![shift(timeOfDay(8, 0, 1, 0), @1.5, zoned) isEqual:first] && ![shift(eight, @2.5, zoned) isEqual:first] && ![shift(eight, @1.5, date(2026, 12, 26)) isEqual:first]);

    // An element of another class is another value, and the boundary refuses it.
    TimelineShift *wrong = shift(eight, (NSNumber *)@"1.5", zoned);
    CHECK(![wrong isEqual:first] && [timeline echoShift:wrong error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
    error = nil;

    // A record keeps its own copy of components that can change.
    eight.hour = 9;
    CHECK(same.start.hour == 8);

    NSArray<TimelineMark *> *marks = @[[TimelineMark day:date(2024, 2, 29)], [TimelineMark clock:timeOfDay(23, 59, 59, 999999000)], [TimelineMark instant:instant(-1)], [TimelineMark lasting:-2.5]];

    for (TimelineMark *mark in marks) {
        TimelineMark *echoed = [timeline echoMark:mark error:&error];
        CHECK([echoed isEqual:mark] && echoed.hash == mark.hash && echoed.tag == mark.tag);
    }

    CHECK([timeline echoMark:marks[1] error:&error].day == nil && [timeline echoMark:marks[3] error:&error].lasting == -2.5 && ![marks[0] isEqual:[TimelineMark day:date(2024, 2, 28)]] && error == nil);
    CHECK([timeline echoMark:[TimelineMark clock:date(2026, 1, 1)] error:&error] == nil && error.code == PolyGlueStatusConversionFailed);
    error = nil;
    CHECK([timeline echoShift:shift(eight, @1, zoned) error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
    error = nil;
    CHECK([timeline echoShift:shift(eight, @(NAN), zoned) error:&error] == nil && error.code == PolyGlueStatusConversionFailed);
}

static void checkRecords(TimelineTimeline *timeline) {
    NSError *error = nil;
    TimelineEvent *event = [[TimelineEvent alloc] initWithDay:date(1969, 12, 31) at:instant(-1) took:-4 entry:[TimelineEntry note:@"x"] later:nil];

    TimelineEvent *described = [timeline describe:event error:&error];
    CHECK([described.day isEqual:date(1970, 1, 1)] && [described.at isEqualToDate:instant(0)] && described.took == -8);
    CHECK([described.entry.note isEqualToString:@"x!"] && [described.later isEqual:date(1969, 12, 31)]);
    CHECK([timeline describe:described error:&error].later == nil);

    TimelineEntry *visited = [timeline visit:[ObjcTimelineGuest new] event:event error:&error];
    CHECK(error == nil && [visited.note isEqualToString:@"1969-12-31 3 -4"]);
}

static TimelineSheet *sheet(double cell, id ratio, NSNumber *peak) {
    NSArray<NSNumber *> *row = @[@1, @2];
    return [[TimelineSheet alloc] initWithOwner:@"ana" storedOwner:@"bia" cells:@[ @[ @1.5 ], @[ @(cell) ] ] ratios:@{@"a" : ratio} peak:peak grid:@[ row ]];
}

// Floats compare the same at any depth of a collection: every NaN is equal, and +0 differs from -0.
static void checkSheets(TimelineTimeline *timeline) {
    NSError *error = nil;
    TimelineSheet *first = sheet(NAN, @(0.0f), @(-0.0));
    TimelineSheet *copied = [timeline echoSheet:first error:&error];
    CHECK(error == nil && [copied.owner isEqualToString:@"ana"] && [copied.storedOwner isEqualToString:@"bia"]);
    CHECK(copied.grid.count == 1 && [copied.grid[0] isEqualToArray:@[@1, @2]] && [copied isEqual:first] && copied.hash == first.hash);
    CHECK([sheet(-NAN, @(0.0f), @(-0.0)) isEqual:first] && sheet(-NAN, @(0.0f), @(-0.0)).hash == first.hash);
    CHECK(![sheet(0.0, @(0.0f), nil) isEqual:sheet(-0.0, @(0.0f), nil)] && ![sheet(1, @(0.0f), nil) isEqual:sheet(1, @(-0.0f), nil)]);
    CHECK(![sheet(1, @(1.0f), @(0.0)) isEqual:sheet(1, @(1.0f), @(-0.0))] && ![sheet(1, @(1.0f), nil) isEqual:sheet(1, [NSNull null], nil)]);

    TimelineReading *reading = [TimelineReading samples:@[ @(NAN), @(-0.0) ]];
    CHECK([[timeline echoReading:reading error:&error] isEqual:[TimelineReading samples:@[ @(-NAN), @(-0.0) ]]]);
    CHECK(![reading isEqual:[TimelineReading samples:@[ @(NAN), @(0.0) ]]] && ![reading isEqual:[TimelineReading missing:@"x"]]);
}

// Lists of dates, instants, durations, uuid values, sets and maps keep every element in order in both directions, and a list keeps duplicate ids.
static void checkAgenda(TimelineTimeline *timeline) {
    NSError *error = nil;
    NSUUID *low = [[NSUUID alloc] initWithUUIDString:@"00000000-0000-4000-8000-0000000000ff"];
    NSUUID *high = [[NSUUID alloc] initWithUUIDString:@"FF000000-0000-4000-8000-000000000001"];
    NSArray<NSDate *> *starts = @[instant(-62135596800000000), instant(0)];
    NSArray<NSNumber *> *lengths = @[@(-0.000000007)];
    TimelineAgenda *agenda = [[TimelineAgenda alloc] initWithDays:@[date(1, 1, 1), date(9999, 12, 31)] starts:starts lengths:lengths ids:@[low, high, low] groups:@[[NSSet setWithObject:@"oak"], [NSSet set]] tables:@[@{@"oak": @2}, @{}]];

    TimelineAgenda *direct = [timeline reverse:agenda error:&error];
    TimelineAgenda *planned = [timeline consult:[ObjcTimelineGuest new] agenda:agenda error:&error];
    CHECK(direct != nil && planned != nil && error == nil);

    for (TimelineAgenda *reversed in @[direct, planned]) {
        CHECK([reversed.days isEqualToArray:@[date(9999, 12, 31), date(1, 1, 1)]] && [reversed.starts isEqualToArray:@[starts[1], starts[0]]] && [reversed.lengths isEqualToArray:lengths]);
        CHECK([reversed.ids isEqualToArray:@[low, high, low]] && [reversed.groups isEqualToArray:@[[NSSet set], [NSSet setWithObject:@"oak"]]] && [reversed.tables isEqualToArray:@[@{}, @{@"oak": @2}]]);
    }

    // An element of the wrong class fails at the boundary instead of being read as a date.
    TimelineAgenda *wrong = [[TimelineAgenda alloc] initWithDays:(NSArray<NSDateComponents *> *)@[lengths[0]] starts:@[] lengths:@[] ids:@[] groups:@[] tables:@[]];
    CHECK([timeline reverse:wrong error:&error] == nil && error.code == 1);
}

// Results cross inside records, optionals and lists, as parameters and back from an Objective-C guest.
static void checkVerdicts(TimelineTimeline *timeline) {
    NSError *error = nil;
    TimelinePoint *corner = [[TimelinePoint alloc] initWithX:3 y:4];
    NSArray<PolyGlueResult *> *history = @[[PolyGlueResult success:@1], [PolyGlueResult failure:@(TimelineMoodBusy)]];
    TimelineVerdict *verdict = [[TimelineVerdict alloc] initWithPoints:[PolyGlueResult success:@4] note:[PolyGlueResult failure:corner] history:history pending:nil];

    TimelineVerdict *reviewed = [timeline review:verdict error:&error];
    CHECK(error == nil && [reviewed.points isEqual:[PolyGlueResult success:@5]] && [reviewed.note isEqual:verdict.note] && reviewed.pending == nil);
    CHECK([reviewed.history isEqualToArray:@[history[1], history[0]]]);

    // A result that only an optional and a list hold crosses both ways.
    PolyGlueResult *step = [PolyGlueResult success:@(1LL << 40)];
    PolyGlueResult *busy = [PolyGlueResult failure:@(TimelineMoodBusy)];
    CHECK([[timeline repeat:step error:&error] isEqualToArray:@[step, step]] && [[timeline repeat:busy error:&error] isEqualToArray:@[busy, busy]]);
    CHECK([[timeline repeat:nil error:&error] isEqualToArray:@[]] && error == nil);

    PolyGlueResult *picked = nil;
    CHECK([timeline pick:[PolyGlueResult success:@3] result:&picked error:&error] && [picked isEqual:[PolyGlueResult success:@6]]);
    CHECK([timeline pick:history[1] result:&picked error:&error] && [picked isEqual:history[1]]);
    CHECK([timeline pick:nil result:&picked error:&error] && picked == nil);

    CHECK([[timeline settle:[PolyGlueResult success:nil] error:&error] isEqualToString:@"done"]);
    CHECK([[timeline settle:[PolyGlueResult failure:corner] error:&error] isEqualToString:@"stopped at 3"]);

    TimelineVerdict *asked = [timeline ask:[ObjcTimelineGuest new] verdict:verdict error:&error];
    CHECK(error == nil && [asked.points isEqual:verdict.points] && [asked.history isEqualToArray:history] && [asked.pending isEqual:[PolyGlueResult failure:[[TimelinePoint alloc] initWithX:7 y:1]]]);

    // An Objective-C implementation reads and writes the views C++ lends it, keeps the DataRef it pins and hands C++ a DataRef.
    ObjcTimelineRetoucher *retoucher = [ObjcTimelineRetoucher new];
    CHECK([[timeline retouch:retoucher error:&error] isEqualToString:@"6:111213:78"]);
    const uint8_t brightened[] = {11, 12, 13};
    CHECK([[retoucher.pinned bytesWithError:&error] isEqualToData:[NSData dataWithBytes:brightened length:sizeof(brightened)]]);

    // An Objective-C implementation and block receive a DataRef inside a record, keep it and return a record with a new one.
    __block PolyGlueData *mountedPhoto = nil;
    NSString *framed = [timeline frame:retoucher
                                 mount:^TimelineProof *_Nullable(TimelineProof *proof, NSError *_Nullable *_Nullable mountError) {
                                     mountedPhoto = proof.photo;
                                     const uint8_t mounted[] = {7};
                                     PolyGlueData *photo = [PolyGlueData dataWithBytesOfData:[NSData dataWithBytes:mounted length:sizeof(mounted)] error:mountError];
                                     return photo == nil ? nil : [[TimelineProof alloc] initWithPhoto:photo caption:[proof.caption stringByAppendingString:@" mounted"]];
                                 }
                                 error:&error];
    const uint8_t proofPhoto[] = {5, 6};
    NSData *expectedProof = [NSData dataWithBytes:proofPhoto length:sizeof(proofPhoto)];
    CHECK([framed isEqualToString:@"dawn framed:67|dusk mounted:7"] && [[retoucher.framed bytesWithError:&error] isEqualToData:expectedProof] && [[mountedPhoto bytesWithError:&error] isEqualToData:expectedProof]);

    // An Objective-C implementation receives and returns a DataRef inside a list, an optional and a result, and a caller passes and receives them.
    CHECK([[timeline collect:retoucher error:&error] isEqualToString:@"321|6"] && retoucher.kept.count == 3);
    const uint8_t dusk[] = {6};
    CHECK([[timeline catalog:retoucher error:&error] isEqualToString:@"dawn:5|noon:7"] && [[retoucher.kept.lastObject bytesWithError:&error] isEqualToData:[NSData dataWithBytes:dusk length:1]]);
    NSDictionary<NSString *, PolyGlueData *> *album = [timeline albumOf:[PolyGlueData dataWithBytesOfData:[NSData dataWithBytes:dusk length:1] error:&error] error:&error];
    CHECK(album.count == 1 && [[album[@"photo"] bytesWithError:&error] isEqualToData:[NSData dataWithBytes:dusk length:1]]);
    const uint8_t bundledFirst[] = {8};
    const uint8_t bundledExtra[] = {9};
    PolyGlueData *bundledPhoto = [PolyGlueData dataWithBytesOfData:[NSData dataWithBytes:bundledFirst length:1] error:&error];
    PolyGlueData *bundledExtraPhoto = [PolyGlueData dataWithBytesOfData:[NSData dataWithBytes:bundledExtra length:1] error:&error];
    NSArray<PolyGlueData *> *bundled = [timeline bundlePhotos:[[TimelineProof alloc] initWithPhoto:bundledPhoto caption:@"dusk"] extra:bundledExtraPhoto error:&error];
    CHECK(bundled.count == 2 && [[bundled[0] bytesWithError:&error] isEqualToData:[NSData dataWithBytes:bundledFirst length:1]] && [[bundled[1] bytesWithError:&error] isEqualToData:[NSData dataWithBytes:bundledExtra length:1]]);
    PolyGlueResult *chosenPhoto = [timeline choosePhoto:bundledPhoto error:&error];
    PolyGlueResult *missing = [timeline choosePhoto:nil error:&error];
    CHECK(chosenPhoto.isSuccess && [[chosenPhoto.value bytesWithError:&error] isEqualToData:[NSData dataWithBytes:bundledFirst length:1]] && !missing.isSuccess && [missing.error isEqualToString:@"missing"]);

    // An async Objective-C implementation keeps the DataRef C++ passes and completes with a new one.
    const uint8_t kept[] = {5, 6};
    CHECK([[timeline mountWith:retoucher error:&error] isEqualToString:@"dusk mounted:89"]);

    // An Objective-C stream of proofs crosses to C++ and comes back, and each item holds its own photo.
    @autoreleasepool {
        PolyGlueStream<TimelineProof *> *relayed = [timeline relayProofs:retoucher error:&error];
        NSMutableArray<NSString *> *captions = [NSMutableArray array];

        for (TimelineProof *proof = nextItem(relayed, &error); proof != nil; proof = nextItem(relayed, &error)) {
            [captions addObject:[NSString stringWithFormat:@"%@:%lu", proof.caption, (unsigned long)[proof.photo bytesWithError:&error].length]];
        }

        CHECK(error == nil && [[captions componentsJoinedByString:@","] isEqualToString:@"proof 0:2,proof 1:3"]);
    }

    // A PolyGlueData is writable only while it is the sole owner of its bytes, so the writes prove the stream released every owner it held for its items.
    for (PolyGlueData *photo in retoucher.streamed) {
        CHECK([photo writeBytes:^(uint8_t *bytes, NSUInteger length) { memset(bytes, 7, length); } error:&error]);
    }

    CHECK(retoucher.streamed.count == 2 && [[retoucher.streamed[1] bytesWithError:&error] isEqualToData:[NSData dataWithBytes:(const uint8_t[]){7, 7, 7} length:3]]);
    CHECK([[timeline developWith:retoucher error:&error] isEqualToString:@"67"] && [[retoucher.developed bytesWithError:&error] isEqualToData:[NSData dataWithBytes:kept length:sizeof(kept)]]);

    // An async C++ operation takes and returns a DataRef. Its completion arrives on a global queue, so the check waits with a semaphore.
    const uint8_t film[] = {1, 2, 3};
    const uint8_t developedFilm[] = {2, 3};
    dispatch_semaphore_t developedDone = dispatch_semaphore_create(0);
    __block NSData *developedBytes = nil;
    [timeline develop:[PolyGlueData dataWithBytesOfData:[NSData dataWithBytes:film length:sizeof(film)] error:&error] completion:^(PolyGlueData *_Nullable result, NSError *_Nullable developError) {
        developedBytes = developError == nil ? [result bytesWithError:nil] : nil;
        dispatch_semaphore_signal(developedDone);
    }];
    CHECK(dispatch_semaphore_wait(developedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && [developedBytes isEqualToData:[NSData dataWithBytes:developedFilm length:sizeof(developedFilm)]]);

    // DataRef values cross inside the records and lists of an async operation in both directions.
    const uint8_t noon[] = {4, 5, 6};
    const uint8_t noonSlice[] = {5, 6};
    dispatch_semaphore_t albumDone = dispatch_semaphore_create(0);
    __block NSArray<TimelineProof *> *proofs = nil;
    TimelineProof *noonProof = [[TimelineProof alloc] initWithPhoto:[PolyGlueData dataWithBytesOfData:[NSData dataWithBytes:noon length:sizeof(noon)] error:&error] caption:@"noon"];
    [timeline album:noonProof completion:^(NSArray<TimelineProof *> *_Nullable result, NSError *_Nullable albumError) {
        proofs = albumError == nil ? result : nil;
        dispatch_semaphore_signal(albumDone);
    }];
    CHECK(dispatch_semaphore_wait(albumDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && proofs.count == 2 && [proofs[1].caption isEqualToString:@"noon copy"] && [[proofs[0].photo bytesWithError:&error] isEqualToData:[NSData dataWithBytes:noon length:sizeof(noon)]] && [[proofs[1].photo bytesWithError:&error] isEqualToData:[NSData dataWithBytes:noonSlice length:sizeof(noonSlice)]]);

    // Hosts cross inside the list and optional of an async operation in both directions.
    dispatch_semaphore_t seatedDone = dispatch_semaphore_create(0);
    __block NSString *seatedName = nil;
    __block int32_t seatedNumber = 0;
    NSArray<TimelinePass *> *passes = @[[[TimelinePass alloc] initWithHost:[timeline invite:@"Ana" error:&error] seat:1], [[TimelinePass alloc] initWithHost:[timeline invite:@"Rui" error:&error] seat:2]];
    [timeline seat:passes completion:^(TimelinePass *_Nullable result, NSError *_Nullable seatError) {
        seatedName = seatError == nil ? [result.host nameWithError:nil] : nil;
        seatedNumber = result.seat;
        dispatch_semaphore_signal(seatedDone);
    }];
    CHECK(dispatch_semaphore_wait(seatedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && [seatedName isEqualToString:@"Rui"] && seatedNumber == 2);
    CHECK([[timeline greetWith:retoucher error:&error] isEqualToString:@"Noa"]);

    // A static async C++ operation completes on a global queue, and a refused one fails with its status and message.
    dispatch_semaphore_t scheduledDone = dispatch_semaphore_create(0);
    __block NSString *scheduled = nil;
    [TimelineTimeline schedule:@"review" minutes:15 completion:^(NSString *_Nullable result, NSError *_Nullable scheduleError) {
        scheduled = scheduleError == nil ? result : nil;
        dispatch_semaphore_signal(scheduledDone);
    }];
    CHECK(dispatch_semaphore_wait(scheduledDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && [scheduled isEqualToString:@"review in 15 minutes"]);
    dispatch_semaphore_t refusedDone = dispatch_semaphore_create(0);
    __block NSError *refused = nil;
    [TimelineTimeline schedule:@"review" minutes:0 completion:^(NSString *_Nullable result, NSError *_Nullable scheduleError) {
        refused = result == nil ? scheduleError : nil;
        dispatch_semaphore_signal(refusedDone);
    }];
    CHECK(dispatch_semaphore_wait(refusedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && refused.code == PolyGlueStatusInvalidArgument && [refused.localizedDescription isEqualToString:@"minutes must be positive"]);

    // A block receives a mutable copy of the lent photo, which goes back to C++, keeps the shared negative and hands C++ a print.
    __block PolyGlueData *negative = nil;
    NSString *tinted = [timeline tint:^PolyGlueData *_Nullable(NSMutableData *photo, PolyGlueData *shade, NSError *_Nullable *_Nullable tintError) {
        const uint8_t offset = ((const uint8_t *)[shade bytesWithError:tintError].bytes)[0];
        uint8_t *bytes = photo.mutableBytes;

        for (NSUInteger index = 0; index < photo.length; index++) {
            bytes[index] += offset;
        }

        negative = shade;
        const uint8_t print[] = {4, 2};
        return [PolyGlueData dataWithBytesOfData:[NSData dataWithBytes:print length:sizeof(print)] error:tintError];
    } error:&error];
    const uint8_t shade[] = {9};
    CHECK([tinted isEqualToString:@"101112:42"] && [[negative bytesWithError:&error] isEqualToData:[NSData dataWithBytes:shade length:sizeof(shade)]]);

    // A history element of the wrong class fails at the boundary instead of being read as a result.
    TimelineVerdict *wrong = [[TimelineVerdict alloc] initWithPoints:verdict.points note:verdict.note history:(NSArray<PolyGlueResult *> *)@[corner] pending:nil];
    CHECK([timeline review:wrong error:&error] == nil && error.code == 1);
}

// Names the host a weak reference locks to, or nil once the host is gone.
static NSString *lockedName(PolyGlueWeakRef<TimelineHost *> *weak) {
    NSError *error = nil;
    TimelineHost *host = [weak lockWithError:&error];
    CHECK(error == nil);
    return host == nil ? nil : [host nameWithError:&error];
}

static void checkWeakReferences(TimelineTimeline *timeline) {
    NSError *error = nil;
    PolyGlueWeakRef<TimelineHost *> *weak = nil;
    PolyGlueWeakRef<TimelineHost *> *other = nil;
    NSArray<PolyGlueWeakRef<TimelineHost *> *> *roster = nil;
    PolyGlueResult *occupant = nil;
    NSArray<TimelineCrowd *> *crowds = nil;
    __block PolyGlueWeakRef<TimelineHost *> *noticed = nil;
    NSMutableArray<TimelineCrowd *> *later = [NSMutableArray array];
    NSMutableArray<PolyGlueWeakRef<TimelineHost *> *> *streamed = [NSMutableArray array];
    NSMutableArray<TimelineCrowd *> *streamedCrowds = [NSMutableArray array];

    @autoreleasepool {
        TimelineHost *ana = [timeline invite:@"Ana" error:&error];
        TimelineHost *bia = [timeline invite:@"Bia" error:&error];
        weak = [[PolyGlueWeakRef alloc] initWithObject:ana error:&error];
        other = [[PolyGlueWeakRef alloc] initWithObject:bia error:&error];
        CHECK(error == nil && weak != nil && [lockedName(weak) isEqualToString:@"Ana"]);

        // C++ keeps the weak reference and returns its own copy, which still locks to the live host.
        CHECK([timeline remember:weak error:&error] && error == nil);
        CHECK([lockedName([timeline recallWithError:&error]) isEqualToString:@"Ana"]);

        // A watch crosses with its target and optional backup, and C++ marks its name.
        TimelineWatch *watched = [timeline rewatch:[[TimelineWatch alloc] initWithName:@"door" target:weak backup:other] error:&error];
        CHECK([watched.name isEqualToString:@"door!"] && [lockedName(watched.target) isEqualToString:@"Ana"] && [lockedName(watched.backup) isEqualToString:@"Bia"]);
        CHECK([timeline rewatch:[[TimelineWatch alloc] initWithName:@"gate" target:weak backup:nil] error:&error].backup == nil);

        // C++ hands the watch to the Objective-C retoucher, which picks the backup and redirects the watch to it.
        TimelineWatch *relayed = [timeline relayWatch:[ObjcTimelineRetoucher new] watch:[[TimelineWatch alloc] initWithName:@"hall" target:weak backup:other] error:&error];
        CHECK(error == nil && [relayed.name isEqualToString:@"hall redirected"] && [lockedName(relayed.target) isEqualToString:@"Bia"] && [lockedName(relayed.backup) isEqualToString:@"Ana"]);

        // A list, a map and a result of weak references cross into C++ and into the Objective-C retoucher, and every copy stays weak.
        roster = [timeline roster:[ObjcTimelineRetoucher new] hosts:@[weak, other] named:@{@"attic": weak, @"barn": other, @"oak": other} error:&error];
        NSMutableArray<NSString *> *names = [NSMutableArray array];

        for (PolyGlueWeakRef<TimelineHost *> *host in roster) {
            [names addObject:lockedName(host) ?: @""];
        }

        CHECK(error == nil && [names isEqualToArray:@[@"Ana", @"Bia", @"Ana", @"Ana", @"Bia"]]);
        occupant = [timeline occupant:@{@"attic": weak} name:@"attic" error:&error];
        CHECK(error == nil && occupant.isSuccess && [lockedName(occupant.value) isEqualToString:@"Ana"]);
        PolyGlueResult *missing = [timeline occupant:@{@"attic": weak} name:@"cellar" error:&error];
        CHECK(error == nil && !missing.isSuccess && [missing.error isEqualToString:@"cellar is empty"]);

        // A record carries weak references in a list, a map and a result, into C++ and into the Objective-C retoucher.
        TimelineCrowd *crowd = [[TimelineCrowd alloc] initWithMembers:@[weak, other] rooms:@{@"attic": weak} lead:[PolyGlueResult success:other]];
        crowds = @[[timeline regroup:crowd error:&error], [timeline relayCrowd:[ObjcTimelineRetoucher new] crowd:crowd error:&error]];
        CHECK(error == nil);

        for (TimelineCrowd *regrouped in crowds) {
            CHECK([lockedName(regrouped.members[0]) isEqualToString:@"Bia"] && [lockedName(regrouped.members[1]) isEqualToString:@"Ana"] && [lockedName(regrouped.rooms[@"attic"]) isEqualToString:@"Ana"] && regrouped.lead.isSuccess && [lockedName(regrouped.lead.value) isEqualToString:@"Bia"]);
        }

        // Weak references cross async operations directly and inside records, into C++ and into the async operation of the Objective-C retoucher.
        dispatch_semaphore_t noticedDone = dispatch_semaphore_create(0);
        [timeline noticeLater:weak completion:^(PolyGlueWeakRef<TimelineHost *> *_Nullable result, NSError *_Nullable laterError) {
            noticed = laterError == nil ? result : nil;
            dispatch_semaphore_signal(noticedDone);
        }];
        CHECK(dispatch_semaphore_wait(noticedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && [lockedName(noticed) isEqualToString:@"Ana"]);
        dispatch_semaphore_t regroupedDone = dispatch_semaphore_create(0);
        void (^collect)(TimelineCrowd *_Nullable, NSError *_Nullable) = ^(TimelineCrowd *_Nullable result, NSError *_Nullable laterError) {
            if (laterError == nil && result != nil) {
                [later addObject:result];
            }

            dispatch_semaphore_signal(regroupedDone);
        };
        [timeline regroupLater:weak crowd:crowd completion:collect];
        CHECK(dispatch_semaphore_wait(regroupedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
        [timeline relayLater:[ObjcTimelineRetoucher new] lead:weak crowd:crowd completion:collect];
        CHECK(dispatch_semaphore_wait(regroupedDone, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0 && later.count == 2);

        for (TimelineCrowd *regrouped in later) {
            CHECK([lockedName(regrouped.members[0]) isEqualToString:@"Bia"] && [lockedName(regrouped.members[1]) isEqualToString:@"Ana"] && [lockedName(regrouped.rooms[@"attic"]) isEqualToString:@"Ana"] && regrouped.lead.isSuccess && [lockedName(regrouped.lead.value) isEqualToString:@"Ana"]);
        }

        // Weak references cross streams directly and inside records, from C++ and from the streams of the Objective-C retoucher through C++.
        for (PolyGlueStream *stream in @[[timeline members:crowd error:&error], [timeline relayMembers:[ObjcTimelineRetoucher new] crowd:crowd error:&error], [timeline crowds:crowd error:&error], [timeline relayCrowds:[ObjcTimelineRetoucher new] crowd:crowd error:&error]]) {
            for (id item = nextItem(stream, &error); item != nil; item = nextItem(stream, &error)) {
                if ([item isKindOfClass:[TimelineCrowd class]]) {
                    [streamedCrowds addObject:item];
                    continue;
                }

                [streamed addObject:item];
            }
        }

        NSMutableArray<NSString *> *streamedNames = [NSMutableArray array];

        for (PolyGlueWeakRef<TimelineHost *> *member in streamed) {
            [streamedNames addObject:lockedName(member) ?: @""];
        }

        for (TimelineCrowd *item in streamedCrowds) {
            [streamedNames addObject:[NSString stringWithFormat:@"%@+%@", lockedName(item.members[0]), lockedName(item.members[1])]];
        }

        CHECK(error == nil && [streamedNames isEqualToArray:@[@"Ana", @"Bia", @"Ana", @"Bia", @"Ana+Bia", @"Ana+Bia", @"Bia+Ana"]]);
    }

    // Once the last strong owner has gone, every weak copy locks to nil, including the one C++ keeps.
    CHECK(lockedName(weak) == nil && lockedName(other) == nil);
    for (PolyGlueWeakRef<TimelineHost *> *member in streamed) {
        CHECK(lockedName(member) == nil);
    }

    for (TimelineCrowd *regrouped in [[crowds arrayByAddingObjectsFromArray:later] arrayByAddingObjectsFromArray:streamedCrowds]) {
        CHECK(lockedName(regrouped.members[0]) == nil && lockedName(regrouped.members[1]) == nil && lockedName(regrouped.rooms[@"attic"]) == nil);
    }

    CHECK(lockedName(noticed) == nil);
    CHECK(roster.count == 5 && lockedName(roster[0]) == nil && lockedName(roster[1]) == nil && lockedName(occupant.value) == nil);
    CHECK(lockedName([timeline recallWithError:&error]) == nil && error == nil);

    // An Objective-C implementation has no native owner to weaken.
    CHECK([[PolyGlueWeakRef alloc] initWithObject:[ObjcTimelineRetoucher new] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
}

// Closing Objective-C ends every weak reference it still holds, and a later use attaches it again.
static void checkClosedReferences(void) {
    NSError *error = nil;
    TimelineTimeline *timeline = [TimelineTimeline createWithError:&error];
    TimelineHost *ana = [timeline invite:@"Ana" error:&error];
    PolyGlueWeakRef<TimelineHost *> *weak = [[PolyGlueWeakRef alloc] initWithObject:ana error:&error];
    CHECK([lockedName(weak) isEqualToString:@"Ana"] && [PolyGlueServiceRegistry closeWithTimeoutMilliseconds:5000 error:&error] && error == nil);

    CHECK([weak lockWithError:&error] == nil && error.code == PolyGlueStatusClosedAttachment);
    error = nil;
    CHECK([[PolyGlueWeakRef alloc] initWithObject:ana error:&error] == nil && error.code == PolyGlueStatusClosedAttachment);
    error = nil;
    CHECK([ana nameWithError:&error] == nil && error.code == PolyGlueStatusClosedAttachment);
    error = nil;
    CHECK(![timeline remember:weak error:&error] && error.code == PolyGlueStatusClosedAttachment);

    error = nil;
    TimelineTimeline *later = [TimelineTimeline createWithError:&error];
    CHECK([[[later invite:@"Bia" error:&error] nameWithError:&error] isEqualToString:@"Bia"] && error == nil);
    CHECK([ana nameWithError:&error] == nil && error.code == PolyGlueStatusClosedAttachment);
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        TimelineTimeline *timeline = [TimelineTimeline createWithError:&error];
        CHECK(timeline != nil && error == nil);
        checkVariants(timeline);
        checkDates(timeline);
        checkTimes(timeline);
        checkInstants(timeline);
        checkDurations(timeline);
        checkShifts(timeline);
        checkRecords(timeline);
        checkSheets(timeline);
        checkAgenda(timeline);
        checkVerdicts(timeline);
        checkWeakReferences(timeline);
        checkClosedReferences();
        printf("Objective-C variants and time passed in time zone %s\n", [NSTimeZone localTimeZone].name.UTF8String);
    }

    return 0;
}
