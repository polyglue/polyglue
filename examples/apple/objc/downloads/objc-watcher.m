#import "objc-watcher.h"

@implementation ObjcWatcher

- (BOOL)observe:(PolyGlueObjcCancellationToken *)cancellation result:(BOOL *)result error:(NSError **)error {
    (void)error;
    *result = cancellation.cancelled;
    return YES;
}

@end
