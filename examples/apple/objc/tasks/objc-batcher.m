#import "objc-batcher.h"

@implementation ObjcBatcher

- (void)batches:(int32_t)arg1 completion:(void (^)(PolyGlueObjcStream<NSNumber *> *_Nullable, NSError *_Nullable))completion {
    __block int64_t next = 1;
    const int64_t last = arg1;

    // The stream arrives later on a global queue, and then counts the batches down to the last one.
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
      completion([PolyGlueObjcStream streamWithProducer:^(void (^deliver)(NSNumber *_Nullable, NSError *_Nullable)) {
                   const int64_t batch = next++;
                   deliver(batch <= last ? @(batch * 100) : nil, nil);
                 }],
                 nil);
    });
}

@end
