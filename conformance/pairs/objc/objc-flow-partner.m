#import "objc-flow-partner.h"

#import <polyglue/objc/result.h>
#import <polyglue/objc/stream.h>
#include <stdatomic.h>
#import "objc-counter.h"
#import "objc-failure.h"
#import "objc-gate.h"
#import "objc-model-partner.h"
#import "pairs-counter.h"
#import "pairs-step.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcFlowPartner ()

@property(atomic, weak, nullable) ObjcCounter *reading;

@end

@implementation ObjcFlowPartner {
    ObjcModelPartner *storedModels;
    ObjcGate *storedGate;
    atomic_bool storedRunning;
}

- (instancetype)init {
    self = [super init];

    if (self != nil) {
        storedModels = [[ObjcModelPartner alloc] init];
        storedGate = [[ObjcGate alloc] init];
    }

    return self;
}

- (void)answerCount:(int32_t)value completion:(void (^)(int32_t result, NSError *_Nullable error))completion {
    [self later:^{
      completion(value + 1, nil);
    }];
}

- (void)answerNames:(NSArray<NSString *> *)value completion:(void (^)(NSArray<NSString *> *_Nullable result, NSError *_Nullable error))completion {
    [self later:^{
      NSError *error = nil;
      completion([self->storedModels nextNames:value error:&error], error);
    }];
}

- (void)answerPage:(PairsBuyerPage *)value completion:(void (^)(PairsBuyerPage *_Nullable result, NSError *_Nullable error))completion {
    [self later:^{
      NSError *error = nil;
      completion([self->storedModels nextPage:value error:&error], error);
    }];
}

- (void)answerNote:(nullable NSString *)value completion:(void (^)(NSString *_Nullable_result result, NSError *_Nullable error))completion {
    [self later:^{
      NSError *error = nil;
      NSString *note = nil;
      [self->storedModels nextNote:value result:&note error:&error];
      completion(note, error);
    }];
}

- (void)answerOutcome:(PolyGlueResult<NSString *, NSNumber *> *)value completion:(void (^)(PolyGlueResult<NSString *, NSNumber *> *_Nullable result, NSError *_Nullable error))completion {
    [self later:^{
      NSError *error = nil;
      completion([self->storedModels nextOutcome:value error:&error], error);
    }];
}

- (void)answerCounter:(NSString *)label completion:(void (^)(id<PairsCounter> _Nullable result, NSError *_Nullable error))completion {
    [self later:^{
      completion([[ObjcCounter alloc] initWithLabel:label start:0], nil);
    }];
}

- (void)answerStep:(int32_t)amount completion:(void (^)(PairsStep _Nullable result, NSError *_Nullable error))completion {
    [self later:^{
      completion(
          ^BOOL(int32_t value, int32_t *result, __unused NSError **error) {
            *result = value + amount;
            return YES;
          },
          nil);
    }];
}

- (void)answerNothingWithCompletion:(void (^)(NSError *_Nullable error))completion {
    [self later:^{
      completion(nil);
    }];
}

// A thread of its own calls the step, because a queue may choose the thread that started the operation.
- (void)callFromThread:(PairsStep)step value:(int32_t)value completion:(void (^)(int32_t result, NSError *_Nullable error))completion {
    [NSThread detachNewThreadWithBlock:^{
      int32_t answer = 0;
      NSError *error = nil;
      step(value, &answer, &error);
      completion(answer, error);
    }];
}

- (void)answerAtOnce:(int32_t)value completion:(void (^)(int32_t result, NSError *_Nullable error))completion {
    completion(value, nil);
}

- (void)answerWhenOpen:(int32_t)value completion:(void (^)(int32_t result, NSError *_Nullable error))completion {
    [storedGate wait:^{
      completion(value, nil);
    }];
}

- (BOOL)openWithError:(NSError *_Nullable *_Nullable)error {
    [storedGate open];
    return YES;
}

- (void)failWithCompletion:(void (^)(int32_t result, NSError *_Nullable error))completion {
    [self later:^{
      completion(0, [ObjcFailure errorWithReason:@"The Objective-C partner fails"]);
    }];
}

- (void)runEndlesslyWithCompletion:(void (^)(int32_t result, NSError *_Nullable error))completion {
    atomic_store(&storedRunning, true);
    [self waitForStop:completion];
}

- (void)waitForStop:(void (^)(int32_t result, NSError *_Nullable error))completion {
    [self later:^{
      if (atomic_load(&self->storedRunning)) {
          [self waitForStop:completion];
          return;
      }

      completion(0, nil);
    }];
}

- (BOOL)stopWithError:(NSError *_Nullable *_Nullable)error {
    atomic_store(&storedRunning, false);
    return YES;
}

- (BOOL)isRunningWithResult:(BOOL *)result error:(NSError *_Nullable *_Nullable)error {
    *result = atomic_load(&storedRunning);
    return YES;
}

- (nullable PolyGlueStream<NSNumber *> *)streamNumbers:(int32_t)count error:(NSError *_Nullable *_Nullable)error {
    __block int32_t next = 0;
    return [PolyGlueStream streamWithProducer:^(void (^deliver)(NSNumber *, NSError *)) {
      deliver(next < count ? @(next++) : nil, nil);
    }];
}

// The producer block alone holds the reading, so the partner sees the end of the stream when the block goes away.
- (nullable PolyGlueStream<NSNumber *> *)streamEndlesslyWithError:(NSError *_Nullable *_Nullable)error {
    ObjcCounter *reading = [[ObjcCounter alloc] initWithLabel:@"reading" start:-1];
    self.reading = reading;
    return [PolyGlueStream streamWithProducer:^(void (^deliver)(NSNumber *, NSError *)) {
      int32_t next = 0;
      [reading add:1 result:&next error:NULL];
      deliver(@(next), nil);
    }];
}

- (BOOL)isStreamingWithResult:(BOOL *)result error:(NSError *_Nullable *_Nullable)error {
    *result = self.reading != nil;
    return YES;
}

// A number is handed over when the reader asks for the one after it.
- (BOOL)producedCountWithResult:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    ObjcCounter *reading = self.reading;
    *result = reading == nil ? 0 : MAX(reading.total, 0);
    return YES;
}

- (nullable PolyGlueStream<NSNumber *> *)streamAndFailWithError:(NSError *_Nullable *_Nullable)error {
    __block int32_t next = 0;
    return [PolyGlueStream streamWithProducer:^(void (^deliver)(NSNumber *, NSError *)) {
      if (next < 2) {
          deliver(@(next++), nil);
      } else {
          deliver(nil, [ObjcFailure errorWithReason:@"The Objective-C partner fails"]);
      }
    }];
}

- (void)later:(dispatch_block_t)work {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_MSEC), dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), work);
}

@end

NS_ASSUME_NONNULL_END
