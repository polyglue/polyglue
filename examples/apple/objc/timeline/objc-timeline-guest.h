#import "objc-timeline-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C guest that C++ calls with an event, its entry and its day.
@interface ObjcTimelineGuest : NSObject <TimelineGuest>
@end

NS_ASSUME_NONNULL_END
