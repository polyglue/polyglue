#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C visitor that C++ calls with an event, its entry and its day.
@interface ObjcTimelineVisitor : NSObject <PolyGlueTimelineVisitor>
@end

NS_ASSUME_NONNULL_END
