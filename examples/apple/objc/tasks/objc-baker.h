#import "objc-tasks-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C baker that completes each async call on a global queue, drops one completion and fails one call.
@interface ObjcBaker : NSObject <TasksBaker>
@end

NS_ASSUME_NONNULL_END
