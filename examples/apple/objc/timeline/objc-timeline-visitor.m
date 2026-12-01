#import "objc-timeline-visitor.h"

@implementation ObjcTimelineVisitor

- (nullable PolyGlueTimelineEntry *)visit:(PolyGlueTimelineEvent *)event entry:(PolyGlueTimelineEntry *)entry day:(PolyGlueDate *)day error:(NSError *_Nullable *_Nullable)error {
    (void)error;

    if (![event.day isEqual:day] || ![event.entry isEqual:entry]) {
        return [PolyGlueTimelineEntry note:@"mismatch"];
    }

    return [PolyGlueTimelineEntry note:[NSString stringWithFormat:@"%@ %u %lld", day, (unsigned)entry.tag, event.took.nanoseconds]];
}

@end
