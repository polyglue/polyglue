#import "objc-batcher.h"

#import <polyglue/objc/stream.h>
#import "tasks-step.h"
#import "tasks-transform.h"

@implementation ObjcBatcher

- (void)batches:(int32_t)count completion:(void (^)(PolyGlueStream<NSNumber *> *_Nullable, NSError *_Nullable))completion {
    __block int64_t next = 1;
    const int64_t last = count;

    // The stream arrives later on a global queue, and then counts the batches down to the last one.
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
      completion([PolyGlueStream streamWithProducer:^(void (^deliver)(NSNumber *_Nullable, NSError *_Nullable)) {
                   const int64_t batch = next++;
                   deliver(batch <= last ? @(batch * 100) : nil, nil);
                 }],
                 nil);
    });
}

// Calls the C++ step from a global queue. The step stays valid until this operation completes.
- (void)knead:(int32_t)count step:(TasksStep)step completion:(void (^)(int32_t, NSError *_Nullable))completion {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
      int32_t total = 0;

      for (int32_t index = 1; index <= count; ++index) {
          int32_t value = 0;
          NSError *error = nil;

          if (!step(index, &value, &error)) {
              completion(0, error);
              return;
          }

          total += value;
      }

      completion(total, nil);
    });
}

// Completes with an Objective-C step block that C++ owns.
- (void)pacing:(int32_t)factor completion:(void (^)(TasksStep _Nullable, NSError *_Nullable))completion {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
      completion(
          ^BOOL(int32_t index, int32_t *result, NSError **failure) {
            (void)failure;
            *result = index * factor;
            return YES;
          },
          nil);
    });
}

- (void)probe:(int32_t)count step:(TasksStep _Nullable)step completion:(void (^)(int32_t, NSError *_Nullable))completion {
    if (step == nil) {
        completion(-1, nil);
        return;
    }

    [self knead:count step:step completion:completion];
}

- (void)lineup:(NSArray<NSString *> *)prefixes completion:(void (^)(NSArray<TasksTransform> *_Nullable, NSError *_Nullable))completion {
    NSMutableArray<TasksTransform> *transforms = [NSMutableArray array];

    for (NSString *prefix in prefixes) {
        [transforms addObject:^NSString *_Nullable(NSString *text, NSError **failure) {
          (void)failure;
          return [prefix stringByAppendingString:text];
        }];
    }

    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
      completion(transforms, nil);
    });
}

@end
