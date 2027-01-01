#import "objc-oven.h"

#import <polyglue/objc/error.h>
#import <polyglue/objc/stream.h>
#include <stdatomic.h>

@implementation ObjcOven {
    atomic_long storedAsked;
    void (^storedDeliver)(NSNumber *_Nullable, NSError *_Nullable);
}

- (NSInteger)asked {
    return atomic_load(&storedAsked);
}

- (nullable PolyGlueStream<NSNumber *> *)rolls:(int32_t)count error:(NSError *_Nullable *_Nullable)error {
    __block int64_t next = 1;
    const int64_t last = count;

    return [PolyGlueStream streamWithProducer:^(void (^deliver)(NSNumber *_Nullable, NSError *_Nullable)) {
      // Each roll is delivered later on a global queue, as real work would be.
      const int64_t roll = next++;

      dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        deliver(roll <= last ? @(roll) : nil, nil);
      });
    }];
}

- (nullable PolyGlueStream<NSString *> *)namesWithError:(NSError *_Nullable *_Nullable)error {
    NSArray<NSString *> *names = @[ @"rye", @"", @"bun" ];
    __block NSUInteger index = 0;

    return [PolyGlueStream streamWithProducer:^(void (^deliver)(NSString *_Nullable, NSError *_Nullable)) {
      deliver(index < names.count ? names[index++] : nil, nil);
    }];
}

- (nullable PolyGlueStream<NSNumber *> *)spoiledWithError:(NSError *_Nullable *_Nullable)error {
    return [PolyGlueStream streamWithProducer:^(void (^deliver)(NSNumber *_Nullable, NSError *_Nullable)) {
      deliver(nil, [NSError errorWithDomain:PolyGlueErrorDomain code:PolyGlueStatusInvalidState userInfo:@{NSLocalizedDescriptionKey : @"The dough spoiled"}]);
    }];
}

- (nullable PolyGlueStream<NSNumber *> *)endlessWithError:(NSError *_Nullable *_Nullable)error {
    __block int64_t next = 1;

    return [PolyGlueStream streamWithProducer:^(void (^deliver)(NSNumber *_Nullable, NSError *_Nullable)) {
      atomic_fetch_add(&self->storedAsked, 1);
      deliver(@(next++), nil);
    }];
}

// The oven keeps the deliver block, so only a reader that leaves ends this stream.
- (nullable PolyGlueStream<NSNumber *> *)silentWithError:(NSError *_Nullable *_Nullable)error {
    self.waiting = [PolyGlueStream streamWithProducer:^(void (^deliver)(NSNumber *_Nullable, NSError *_Nullable)) {
      self->storedDeliver = [deliver copy];
    }];
    return self.waiting;
}

- (nullable PolyGlueStream<NSNumber *> *)droppedWithError:(NSError *_Nullable *_Nullable)error {
    return [PolyGlueStream streamWithProducer:^(void (^deliver)(NSNumber *_Nullable, NSError *_Nullable)) {
      (void)deliver;
    }];
}

@end
