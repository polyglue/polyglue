#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C watcher that reports whether the token C++ passes is cancelled.
@interface ObjcWatcher : NSObject <PolyGlueDownloadsWatcher>
@end

NS_ASSUME_NONNULL_END
