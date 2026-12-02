#import "objc-timeline-visitor.h"

@implementation ObjcTimelineVisitor

- (nullable TimelineEntry *)visit:(TimelineEvent *)event entry:(TimelineEntry *)entry day:(PolyGlueDate *)day error:(NSError *_Nullable *_Nullable)error {
    (void)error;

    if (![event.day isEqual:day] || ![event.entry isEqual:entry]) {
        return [TimelineEntry note:@"mismatch"];
    }

    return [TimelineEntry note:[NSString stringWithFormat:@"%@ %u %lld", day, (unsigned)entry.tag, event.took.nanoseconds]];
}

@end
