#import "objc-timeline-guest.h"

#import <polyglue/objc/result.h>
#import "timeline-agenda.h"
#import "timeline-entry.h"
#import "timeline-event.h"
#import "timeline-verdict.h"

@implementation ObjcTimelineGuest

- (nullable TimelineEntry *)visit:(TimelineEvent *)event entry:(TimelineEntry *)entry day:(NSDateComponents *)day error:(NSError *_Nullable *_Nullable)error {
    (void)error;

    if (![event.day isEqual:day] || ![event.entry isEqual:entry]) {
        return [TimelineEntry note:@"mismatch"];
    }

    return [TimelineEntry note:[NSString stringWithFormat:@"%ld-%ld-%ld %u %g", (long)day.year, (long)day.month, (long)day.day, (unsigned)entry.tag, event.took]];
}

- (nullable TimelineAgenda *)plan:(TimelineAgenda *)agenda error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    NSArray *days = agenda.days.reverseObjectEnumerator.allObjects;
    NSArray *starts = agenda.starts.reverseObjectEnumerator.allObjects;
    NSArray *lengths = agenda.lengths.reverseObjectEnumerator.allObjects;
    NSArray *ids = agenda.ids.reverseObjectEnumerator.allObjects;
    NSArray *groups = agenda.groups.reverseObjectEnumerator.allObjects;
    NSArray *tables = agenda.tables.reverseObjectEnumerator.allObjects;
    return [[TimelineAgenda alloc] initWithDays:days starts:starts lengths:lengths ids:ids groups:groups tables:tables];
}

// The next time is one microsecond later, and a time with a second fails the call, because the guest answers without an hour.
- (nullable NSDateComponents *)nextTime:(NSDateComponents *)at error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    NSDateComponents *next = [[NSDateComponents alloc] init];
    next.hour = at.second == 0 ? at.hour : NSDateComponentUndefined;
    next.minute = at.minute;
    next.nanosecond = at.nanosecond + 1999;
    return next;
}

// A visit takes one second for each hour of the day, and one at midnight has no length.
- (BOOL)stay:(NSDateComponents *)at result:(NSTimeInterval *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    *result = at.hour == 0 ? NAN : at.hour;
    return YES;
}

// The guest keeps the verdict but records why it is not done as the pending outcome.
- (nullable TimelineVerdict *)judge:(TimelineVerdict *)verdict done:(PolyGlueResult *)done error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return [[TimelineVerdict alloc] initWithPoints:verdict.points note:verdict.note history:verdict.history pending:done];
}

@end
