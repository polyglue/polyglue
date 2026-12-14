#import "objc-timeline-guest.h"

@implementation ObjcTimelineGuest

- (nullable TimelineEntry *)visit:(TimelineEvent *)event entry:(TimelineEntry *)entry day:(PolyGlueDate *)day error:(NSError *_Nullable *_Nullable)error {
    (void)error;

    if (![event.day isEqual:day] || ![event.entry isEqual:entry]) {
        return [TimelineEntry note:@"mismatch"];
    }

    return [TimelineEntry note:[NSString stringWithFormat:@"%@ %u %lld", day, (unsigned)entry.tag, event.took.nanoseconds]];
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

// The guest keeps the verdict but records why it is not done as the pending outcome.
- (nullable TimelineVerdict *)judge:(TimelineVerdict *)verdict done:(TimelineVoidPointResult *)done error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return [[TimelineVerdict alloc] initWithPoints:verdict.points note:verdict.note history:verdict.history pending:done];
}

@end
