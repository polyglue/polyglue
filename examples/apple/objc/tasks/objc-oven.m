#import "objc-oven.h"

#include <stdatomic.h>

@implementation ObjcOven {
    atomic_long storedAsked;
}

- (NSInteger)asked {
    return atomic_load(&storedAsked);
}

- (nullable PolyGlueObjcStream<NSNumber *> *)rolls:(int32_t)count error:(NSError *_Nullable *_Nullable)error {
    __block int64_t next = 1;
    const int64_t last = count;

    return [PolyGlueObjcStream streamWithProducer:^(void (^deliver)(NSNumber *_Nullable, NSError *_Nullable)) {
      // Each roll is delivered later on a global queue, as real work would be.
      const int64_t roll = next++;

      dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        deliver(roll <= last ? @(roll) : nil, nil);
      });
    }];
}

- (nullable PolyGlueObjcStream<NSString *> *)namesWithError:(NSError *_Nullable *_Nullable)error {
    NSArray<NSString *> *names = @[ @"rye", @"", @"bun" ];
    __block NSUInteger index = 0;

    return [PolyGlueObjcStream streamWithProducer:^(void (^deliver)(NSString *_Nullable, NSError *_Nullable)) {
      deliver(index < names.count ? names[index++] : nil, nil);
    }];
}

- (nullable PolyGlueObjcStream<NSNumber *> *)spoiledWithError:(NSError *_Nullable *_Nullable)error {
    return [PolyGlueObjcStream streamWithProducer:^(void (^deliver)(NSNumber *_Nullable, NSError *_Nullable)) {
      deliver(nil, [NSError errorWithDomain:PolyGlueObjcErrorDomain code:PolyGlueStatusInvalidState userInfo:@{NSLocalizedDescriptionKey : @"The dough spoiled"}]);
    }];
}

- (nullable PolyGlueObjcStream<NSNumber *> *)endlessWithError:(NSError *_Nullable *_Nullable)error {
    __block int64_t next = 1;

    return [PolyGlueObjcStream streamWithProducer:^(void (^deliver)(NSNumber *_Nullable, NSError *_Nullable)) {
      atomic_fetch_add(&self->storedAsked, 1);
      deliver(@(next++), nil);
    }];
}

@end
