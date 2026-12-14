#import "objc-tasks-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C batcher that completes an async operation with a stream of batches.
@interface ObjcBatcher : NSObject <TasksBatcher>
@end

NS_ASSUME_NONNULL_END
