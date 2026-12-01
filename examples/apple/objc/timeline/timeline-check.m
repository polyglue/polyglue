#import "objc-timeline-visitor.h"
#import "timeline-tags.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

static PolyGlueDate *date(NSInteger year, NSInteger month, NSInteger day) {
    PolyGlueDate *value = [PolyGlueDate dateWithYear:year month:month day:day];
    CHECK(value != nil);
    return value;
}

static void checkVariants(PolyGlueTimelineTimeline *timeline) {
    NSError *error = nil;
    PolyGlueTimelinePoint *point = [[PolyGlueTimelinePoint alloc] initWithX:1.5 y:-2.0];

    PolyGlueTimelineEntry *count = [timeline echo:[PolyGlueTimelineEntry count:41] error:&error];
    CHECK(count.tag == PolyGlueTimelineEntryTagCount && count.count == 42 && count.note == nil && count.spot == nil);
    CHECK([[timeline echo:[PolyGlueTimelineEntry ratio:-0.75] error:&error] isEqual:[PolyGlueTimelineEntry ratio:-1.5]]);
    CHECK([[timeline echo:[PolyGlueTimelineEntry note:@"Olá"] error:&error].note isEqualToString:@"Olá!"]);
    CHECK([[timeline echo:[PolyGlueTimelineEntry spot:point] error:&error] isEqual:[PolyGlueTimelineEntry spot:[[PolyGlueTimelinePoint alloc] initWithX:-2.0 y:1.5]]]);
    CHECK([timeline echo:[PolyGlueTimelineEntry feeling:PolyGlueTimelineMoodCalm] error:&error].feeling == PolyGlueTimelineMoodBusy);
    CHECK([[timeline echo:[PolyGlueTimelineEntry maybe:@7] error:&error].maybe isEqualToNumber:@8]);

    PolyGlueTimelineEntry *absent = [timeline echo:[PolyGlueTimelineEntry maybe:nil] error:&error];
    CHECK(absent.tag == PolyGlueTimelineEntryTagMaybe && absent.maybe == nil);
    CHECK([[timeline echo:[PolyGlueTimelineEntry blank] error:&error] isEqual:[PolyGlueTimelineEntry count:0]]);
    CHECK(![[PolyGlueTimelineEntry count:1] isEqual:[PolyGlueTimelineEntry maybe:@1]]);
    CHECK([PolyGlueTimelineEntry note:@"a"].hash == [PolyGlueTimelineEntry note:@"a"].hash);

    PolyGlueTimelineFlag *level = [timeline flip:[PolyGlueTimelineFlag off] error:&error];
    CHECK(level.tag == PolyGlueTimelineFlagTagLevel && level.level == 1);
    PolyGlueTimelineFlag *weight = [timeline flip:[PolyGlueTimelineFlag level:3] error:&error];
    CHECK(weight.tag == PolyGlueTimelineFlagTagWeight && weight.weight == 1.5f && weight.level == 0);
    CHECK([[timeline flip:weight error:&error] isEqual:[PolyGlueTimelineFlag off]]);

    PolyGlueTimelineEntry *result = nil;
    CHECK([timeline maybe:nil result:&result error:&error] && [result.note isEqualToString:@"none"]);
    CHECK([timeline maybe:[PolyGlueTimelineEntry blank] result:&result error:&error] && result == nil);
    CHECK([timeline maybe:[PolyGlueTimelineEntry count:1] result:&result error:&error] && result.count == 2);
    CHECK(error == nil);

    CHECK([TimelineTags rejectsUnknownTags]);
}

static void checkDates(PolyGlueTimelineTimeline *timeline) {
    NSError *error = nil;
    CHECK(date(1970, 1, 1).daysSinceEpoch == 0 && date(1969, 12, 31).daysSinceEpoch == -1);
    CHECK(date(1, 1, 1).daysSinceEpoch == -719162 && date(9999, 12, 31).daysSinceEpoch == 2932896);
    CHECK([PolyGlueDate dateWithYear:2023 month:2 day:29] == nil && [PolyGlueDate dateWithYear:0 month:12 day:31] == nil && [PolyGlueDate dateWithYear:10000 month:1 day:1] == nil);
    CHECK([PolyGlueDate dateWithDaysSinceEpoch:-719163] == nil && [PolyGlueDate dateWithDaysSinceEpoch:2932897] == nil);

    PolyGlueDate *early = [PolyGlueDate dateWithDaysSinceEpoch:-719162];
    CHECK(early.year == 1 && early.month == 1 && early.day == 1);
    CHECK([[date(2024, 2, 29) description] isEqualToString:@"2024-02-29"]);
    CHECK([[PolyGlueDate dateWithDateComponents:date(1600, 2, 29).dateComponents] isEqual:date(1600, 2, 29)]);

    CHECK([[timeline nextDay:date(1969, 12, 31) error:&error] isEqual:date(1970, 1, 1)]);
    CHECK([[timeline nextDay:date(2024, 2, 28) error:&error] isEqual:date(2024, 2, 29)]);
    CHECK([[timeline nextDay:date(1, 1, 1) error:&error] isEqual:date(1, 1, 2)]);
    CHECK(error == nil);

    // C++ steps past 9999-12-31, so the result is outside the range a date may cross.
    CHECK([timeline nextDay:date(9999, 12, 31) error:&error] == nil && error.code == PolyGlueStatusInvalidDescriptor);
}

static void checkInstants(PolyGlueTimelineTimeline *timeline) {
    NSError *error = nil;
    PolyGlueTimestamp *origin = [PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:0];
    PolyGlueTimestamp *before = [PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:-1];

    CHECK([PolyGlueTimestamp timestampWithDate:[NSDate dateWithTimeIntervalSince1970:-0.0000015]].microsecondsSinceEpoch == -2);
    CHECK([PolyGlueTimestamp timestampWithDate:[NSDate dateWithTimeIntervalSince1970:1.25]].microsecondsSinceEpoch == 1250000);
    CHECK([PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:1250000].date.timeIntervalSince1970 == 1.25);
    CHECK([PolyGlueTimestamp timestampWithDate:[NSDate distantFuture]] != nil && [PolyGlueTimestamp timestampWithDate:[NSDate dateWithTimeIntervalSince1970:1e300]] == nil);

    CHECK([timeline shift:before by:[PolyGlueDuration durationWithNanoseconds:-1500] error:&error].microsecondsSinceEpoch == -3);
    CHECK([timeline shift:[PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:INT64_MIN + 2] by:[PolyGlueDuration durationWithNanoseconds:-1000] error:&error].microsecondsSinceEpoch == INT64_MIN + 1);
    CHECK([timeline span:before to:origin error:&error].nanoseconds == 1000);

    // A uuid keeps its 16 network-order bytes in both directions, and an invalid text form never becomes an NSUUID.
    NSUUID *low = [[NSUUID alloc] initWithUUIDString:@"00000000-0000-4000-8000-0000000000ff"];
    NSUUID *high = [[NSUUID alloc] initWithUUIDString:@"FF000000-0000-4000-8000-000000000001"];
    CHECK([[timeline newest:[NSSet setWithObjects:low, high, nil] latest:low error:&error] isEqual:high]);
    CHECK([[NSUUID alloc] initWithUUIDString:@"ff000000-0000-4000-8000-00000000000g"] == nil);
    CHECK([timeline span:origin to:[PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:1500000] error:&error].timeInterval == 1.5);
    CHECK(error == nil);

    CHECK([PolyGlueDuration durationWithTimeInterval:1.5].nanoseconds == 1500000000 && [PolyGlueDuration durationWithTimeInterval:-0.000000002].nanoseconds == -2);
    CHECK([PolyGlueDuration durationWithTimeInterval:1e19] == nil && [PolyGlueDuration durationWithTimeInterval:NAN] == nil);
    CHECK([[PolyGlueDuration durationWithNanoseconds:INT64_MIN] isEqual:[PolyGlueDuration durationWithNanoseconds:INT64_MIN]]);
}

static void checkRecords(PolyGlueTimelineTimeline *timeline) {
    NSError *error = nil;
    PolyGlueTimestamp *at = [PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:INT64_MAX - 1];
    PolyGlueDuration *took = [PolyGlueDuration durationWithNanoseconds:-4];
    PolyGlueTimelineEvent *event = [[PolyGlueTimelineEvent alloc] initWithDay:date(1969, 12, 31) at:at took:took entry:[PolyGlueTimelineEntry note:@"x"] later:nil];

    PolyGlueTimelineEvent *described = [timeline describe:event error:&error];
    CHECK([described.day isEqual:date(1970, 1, 1)] && described.at.microsecondsSinceEpoch == INT64_MAX && described.took.nanoseconds == -8);
    CHECK([described.entry.note isEqualToString:@"x!"] && [described.later isEqual:date(1969, 12, 31)]);
    CHECK([timeline describe:described error:&error].later == nil);

    PolyGlueTimelineEntry *visited = [timeline visit:[ObjcTimelineVisitor new] event:event error:&error];
    CHECK(error == nil && [visited.note isEqualToString:@"1969-12-31 3 -4"]);
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        PolyGlueTimelineTimeline *timeline = [PolyGlueTimelineTimeline createWithError:&error];
        CHECK(timeline != nil && error == nil);
        checkVariants(timeline);
        checkDates(timeline);
        checkInstants(timeline);
        checkRecords(timeline);
        printf("Objective-C variants and time passed in time zone %s\n", [NSTimeZone localTimeZone].name.UTF8String);
    }

    return 0;
}
