#import "objc-timeline-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C visitor that C++ calls with an event, its entry and its day.
@interface ObjcTimelineVisitor : NSObject <TimelineVisitor>
@end

NS_ASSUME_NONNULL_END
