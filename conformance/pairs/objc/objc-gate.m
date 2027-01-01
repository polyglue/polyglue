#import "objc-gate.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcGate {
    NSMutableArray<dispatch_block_t> *_Nullable storedWaiting;
    NSUInteger storedOpenings;
}

- (void)open {
    dispatch_block_t work = nil;

    @synchronized(self) {
        work = storedWaiting.firstObject;

        if (work == nil) {
            ++storedOpenings;
        } else {
            [storedWaiting removeObjectAtIndex:0];
        }
    }

    if (work != nil) {
        work();
    }
}

- (void)wait:(dispatch_block_t)work {
    @synchronized(self) {
        if (storedOpenings == 0) {
            storedWaiting = storedWaiting ?: [NSMutableArray array];
            [storedWaiting addObject:[work copy]];
            return;
        }

        --storedOpenings;
    }

    work();
}

@end

NS_ASSUME_NONNULL_END
