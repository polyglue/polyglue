#import "objc-flow-consumer.h"

#import <polyglue/objc/error.h>
#import <polyglue/objc/result.h>
#import <polyglue/objc/stream.h>
#import "pairs-buyer-page.h"
#import "pairs-buyer.h"
#import "pairs-counter.h"
#import "pairs-level.h"
#import "pairs-step.h"
#import "objc-answer.h"
#import "objc-counter.h"
#import "objc-model-partner.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcFlowConsumer ()

@property(nonatomic, readonly) id<PairsFlowPartner> partner;
@property(nonatomic, readonly) ObjcRecorder *recorder;

@end

@implementation ObjcFlowConsumer

- (instancetype)initWithPartner:(id<PairsFlowPartner>)partner recorder:(ObjcRecorder *)recorder {
    self = [super init];

    if (self != nil) {
        _partner = partner;
        _recorder = recorder;
    }

    return self;
}

- (void)verify {
    [self verifyCategories];
    [self verifyThread];
    [self verifyCompletion];
    [self verifyEnds];
    [self verifyDemand];
}

- (void)verifyCategories {
    ObjcModelPartner *rules = [[ObjcModelPartner alloc] init];
    NSArray<NSString *> *names = @[ @"a", @"b" ];
    PairsBuyerPage *page = [[PairsBuyerPage alloc] initWithItems:@[ [[PairsBuyer alloc] initWithName:@"a" level:PairsLevelLow] ] next:41];
    PolyGlueResult *fine = [PolyGlueResult success:@"fine"];
    ObjcAnswer *count = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner answerCount:5
                     completion:^(int32_t result, NSError *error) {
                       done(@(result), error);
                     }];
    }];
    ObjcAnswer *reversed = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner answerNames:names
                     completion:^(NSArray<NSString *> *result, NSError *error) {
                       done(result, error);
                     }];
    }];
    ObjcAnswer *next = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner answerPage:page
                    completion:^(PairsBuyerPage *result, NSError *error) {
                      done(result, error);
                    }];
    }];
    const BOOL values = [count.value isEqual:@6] && [reversed.value isEqual:[rules nextNames:names error:NULL]] && [next.value isEqual:[rules nextPage:page error:NULL]];
    ObjcAnswer *found = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner answerNote:nil
                    completion:^(NSString *result, NSError *error) {
                      done(result, error);
                    }];
    }];
    ObjcAnswer *missing = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner answerNote:@"found"
                    completion:^(NSString *result, NSError *error) {
                      done(result, error);
                    }];
    }];
    ObjcAnswer *outcome = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner answerOutcome:fine
                       completion:^(PolyGlueResult *result, NSError *error) {
                         done(result, error);
                       }];
    }];
    const BOOL wrapped = [found.value isEqual:@"found"] && missing.value == nil && missing.error == nil && [outcome.value isEqual:[rules nextOutcome:fine error:NULL]];
    ObjcAnswer *counter = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner answerCounter:@"late"
                       completion:^(id<PairsCounter> result, NSError *error) {
                         done(result, error);
                       }];
    }];
    ObjcAnswer *step = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner answerStep:30
                    completion:^(PairsStep result, NSError *error) {
                      done(result, error);
                    }];
    }];
    int32_t total = 0;
    int32_t raised = 0;
    PairsStep raise = step.value;
    const BOOL references = [counter.value add:6 result:&total error:NULL] && total == 6 && raise != nil && raise(3, &raised, NULL) && raised == 33;
    ObjcAnswer *nothing = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner answerNothingWithCompletion:^(NSError *error) {
        done(nil, error);
      }];
    }];
    [self requireAsync:values && wrapped && references && nothing.error == nil id:@"every-return-category"];
}

- (void)verifyThread {
    NSThread *caller = NSThread.currentThread;
    __block NSThread *called = nil;
    PairsStep step = ^BOOL(int32_t value, int32_t *result, __unused NSError **error) {
      called = NSThread.currentThread;
      *result = value + 10;
      return YES;
    };
    ObjcAnswer *answer = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner callFromThread:step
                             value:8
                        completion:^(int32_t result, NSError *error) {
                          done(@(result), error);
                        }];
    }];
    [self.recorder require:[answer.value isEqual:@18] && called != nil && called != caller id:@"callbacks.callback.thread-affinity" usage:@"callback-and-stream"];
}

- (void)verifyCompletion {
    ObjcAnswer *once = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner answerAtOnce:7
                      completion:^(int32_t result, NSError *error) {
                        done(@(result), error);
                      }];
    }];
    [self requireAsync:[once.value isEqual:@7] && once.error == nil id:@"inline-completion"];
    ObjcCounter *answers = [[ObjcCounter alloc] initWithLabel:@"answers" start:0];
    [self.partner answerWhenOpen:8
                      completion:^(int32_t result, NSError *error) {
                        int32_t total = 0;
                        [answers add:error == nil ? result : -1 result:&total error:NULL];
                      }];
    [NSThread sleepForTimeInterval:0.02];
    const BOOL early = answers.total != 0;
    const BOOL opened = [self.partner openWithError:NULL];
    const BOOL answered = [ObjcRecorder becomes:^BOOL {
      return answers.total != 0;
    }];
    [self requireAsync:!early && opened && answered && answers.total == 8 id:@"delayed-completion"];
    ObjcAnswer *failed = [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [self.partner failWithCompletion:^(int32_t result, NSError *error) {
        done(@(result), error);
      }];
    }];
    [self requireAsync:failed.error.code == PolyGlueStatusProviderFailed id:@"error"];
}

- (void)verifyEnds {
    NSMutableArray<NSNumber *> *expected = [NSMutableArray array];

    for (int32_t number = 0; number < 100; ++number) {
        [expected addObject:@(number)];
    }

    NSMutableArray<NSNumber *> *numbers = [NSMutableArray array];
    NSError *error = [self read:[self.partner streamNumbers:100 error:NULL] into:numbers];
    [self requireStream:error == nil && [numbers isEqualToArray:expected] id:@"ordering"];
    NSMutableArray<NSNumber *> *items = [NSMutableArray array];
    NSError *failure = [self read:[self.partner streamAndFailWithError:NULL] into:items];
    const BOOL prefix = items.count <= 2 && [items isEqualToArray:[@[ @0, @1 ] subarrayWithRange:NSMakeRange(0, items.count)]];
    [self requireStream:prefix && failure.code == PolyGlueStatusProviderFailed id:@"terminal-state"];
}

// The reader asks for one number at a time, so the partner can be at most two numbers ahead of a slow reader.
- (void)verifyDemand {
    PolyGlueStream<NSNumber *> *stream = [self.partner streamEndlesslyWithError:NULL];
    BOOL close = stream != nil;
    BOOL ordered = YES;

    for (int32_t number = 0; number < 6; ++number) {
        int32_t produced = INT32_MAX;
        ordered = ordered && [[self next:stream].value isEqual:@(number)];
        [NSThread sleepForTimeInterval:0.03];
        close = [self.partner producedCountWithResult:&produced error:NULL] && close && produced <= number + 3;
    }

    const BOOL streamed = [self isStreaming];
    [stream cancel];
    [self requireStream:close id:@"backpressure"];
    [self requireStream:ordered id:@"slow-consumer"];
    const BOOL ended = [ObjcRecorder becomes:^BOOL {
      return ![self isStreaming];
    }];
    [self requireStream:streamed && ended id:@"cancellation"];
}

// Reads until the end and returns the error of the stream.
- (nullable NSError *)read:(nullable PolyGlueStream<NSNumber *> *)stream into:(NSMutableArray<NSNumber *> *)items {
    ObjcAnswer *item = [self next:stream];

    while (item.value != nil) {
        [items addObject:item.value];
        item = [self next:stream];
    }

    return item.error;
}

- (ObjcAnswer *)next:(nullable PolyGlueStream<NSNumber *> *)stream {
    return [ObjcAnswer waitFor:^(void (^done)(id, NSError *)) {
      [stream nextWithCompletion:done];
    }];
}

- (BOOL)isStreaming {
    BOOL streaming = NO;
    return [self.partner isStreamingWithResult:&streaming error:NULL] && streaming;
}

- (void)requireAsync:(BOOL)condition id:(NSString *)name {
    [self.recorder require:condition id:[@"async.async." stringByAppendingString:name] usage:@"async"];
}

- (void)requireStream:(BOOL)condition id:(NSString *)name {
    [self.recorder require:condition id:[@"streams.stream." stringByAppendingString:name] usage:@"callback-and-stream"];
}

@end

NS_ASSUME_NONNULL_END
