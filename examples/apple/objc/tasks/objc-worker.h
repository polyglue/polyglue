#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C worker that completes each async call on a global queue, drops one completion and fails one call.
@interface ObjcWorker : NSObject <PolyGlueTasksWorker>
@end

NS_ASSUME_NONNULL_END
