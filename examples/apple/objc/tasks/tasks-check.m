#import "objc-baker.h"
#import "objc-batcher.h"
#import "objc-oven.h"
#import "objc-taster.h"
#import "tasks-refusals.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(...)                                                                    \
    do {                                                                              \
        if (!(__VA_ARGS__)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); \
            abort();                                                                  \
        }                                                                             \
    } while (0)

// Each completion arrives on a global queue, so the check waits for it with a semaphore.
static void await(void (^start)(dispatch_semaphore_t done)) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    start(done);
    CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
}

static void checkCompletions(TasksBakery *bakery) {
    TasksOrder *order = [[TasksOrder alloc] initWithName:@"a" size:3];
    __block int32_t count = 0;
    __block NSError *failure = nil;
    await(^(dispatch_semaphore_t done) {
      [bakery count:order
          completion:^(int32_t result, NSError *error) {
            count = result;
            failure = error;
            CHECK(![NSThread isMainThread]);
            dispatch_semaphore_signal(done);
          }];
    });
    CHECK(count == 6 && failure == nil);

    __block TasksOrder *repeated = nil;
    await(^(dispatch_semaphore_t done) {
      [bakery repeat:order
          completion:^(TasksOrder *result, NSError *error) {
            repeated = result;
            failure = error;
            dispatch_semaphore_signal(done);
          }];
    });
    CHECK(failure == nil && [repeated.name isEqualToString:@"a!"] && repeated.size == 4);

    await(^(dispatch_semaphore_t done) {
      [bakery resetWithCompletion:^(NSError *error) {
        failure = error;
        dispatch_semaphore_signal(done);
      }];
    });
    CHECK(failure == nil);

    __block NSString *found = nil;
    await(^(dispatch_semaphore_t done) {
      [bakery find:@"key"
          completion:^(NSString *result, NSError *error) {
            found = result;
            failure = error;
            dispatch_semaphore_signal(done);
          }];
    });
    CHECK(failure == nil && [found isEqualToString:@"found key"]);

    await(^(dispatch_semaphore_t done) {
      [bakery find:@"none"
          completion:^(NSString *result, NSError *error) {
            found = result;
            failure = error;
            dispatch_semaphore_signal(done);
          }];
    });
    CHECK(failure == nil && found == nil);

    __block TasksReceipt *receipt = nil;
    await(^(dispatch_semaphore_t done) {
      [bakery open:@"h"
          completion:^(TasksReceipt *result, NSError *error) {
            receipt = result;
            failure = error;
            dispatch_semaphore_signal(done);
          }];
    });
    NSError *error = nil;
    CHECK(failure == nil && [[receipt labelWithError:&error] isEqualToString:@"receipt h"]);

    __block BOOL flagged = YES;
    await(^(dispatch_semaphore_t done) {
      [bakery flag:YES
          completion:^(BOOL result, NSError *error) {
            flagged = result;
            failure = error;
            dispatch_semaphore_signal(done);
          }];
    });
    CHECK(failure == nil && !flagged);

    await(^(dispatch_semaphore_t done) {
      [bakery refuseWithCompletion:^(int32_t result, NSError *error) {
        count = result;
        failure = error;
        dispatch_semaphore_signal(done);
      }];
    });
    CHECK(count == 0 && [failure.domain isEqualToString:PolyGlueObjcErrorDomain] && failure.code == PolyGlueStatusInvalidState);
    CHECK([failure.localizedDescription isEqualToString:@"The bakery is closed"]);
}

static void checkCallbacks(TasksBakery *bakery) {
    NSError *error = nil;
    NSMutableArray<NSString *> *reports = [NSMutableArray array];
    int32_t steps = 0;
    CHECK([bakery progress:3
                    report:^BOOL(int32_t done, int32_t total, NSError **failure) {
                      (void)failure;
                      [reports addObject:[NSString stringWithFormat:@"%d/%d", done, total]];
                      return YES;
                    }
                    result:&steps
                     error:&error]);
    CHECK(steps == 3 && [reports isEqualToArray:(@[ @"1/3", @"2/3", @"3/3" ])]);

    // A block calls C++ again with a block of its own.
    int32_t outer = 0;
    CHECK([bakery progress:3
                    report:^BOOL(int32_t done, int32_t total, NSError **failure) {
                      (void)done;
                      (void)total;
                      int32_t inner = 0;
                      return [bakery progress:2
                                       report:^BOOL(int32_t innerDone, int32_t innerTotal, NSError **innerFailure) {
                                         (void)innerDone;
                                         (void)innerTotal;
                                         (void)innerFailure;
                                         return YES;
                                       }
                                       result:&inner
                                        error:failure] &&
                             inner == 2;
                    }
                    result:&outer
                     error:&error]);
    CHECK(outer == 3);

    __block int32_t fired = 0;
    CHECK([bakery
         keep:^BOOL(int32_t done, int32_t total, NSError **failure) {
           (void)failure;
           fired = done * 1000 + total;
           return YES;
         }
        error:&error]);
    int32_t done = 0;
    CHECK([bakery fire:5 result:&done error:&error] && done == 5 && fired == 5100);

    __block int32_t calls = 0;
    int32_t accepted = 0;
    CHECK([bakery
          once:^BOOL(int32_t value, int32_t total, NSError **failure) {
            (void)value;
            (void)total;
            (void)failure;
            calls += 1;
            return YES;
          }
        result:&accepted
         error:&error]);
    CHECK(accepted == 1 && calls == 1);

    NSString *applied = [bakery
        apply:^NSString *(NSString *text, NSError **failure) {
          (void)failure;
          return text.uppercaseString;
        }
         text:@"olá"
        error:&error];
    CHECK([applied isEqualToString:@"OLÁ|"]);
    error = nil;
    CHECK([bakery
              apply:^NSString *(NSString *text, NSError **failure) {
                (void)text;
                *failure = [NSError errorWithDomain:PolyGlueObjcErrorDomain code:PolyGlueStatusInvalidState userInfo:nil];
                return nil;
              }
               text:@"x"
              error:&error] == nil &&
          error.code == PolyGlueStatusInvalidState);

    ObjcTaster *taster = [[ObjcTaster alloc] init];
    int32_t visited = 0;
    error = nil;
    CHECK([bakery visit:taster result:&visited error:&error] && visited == 60);
    CHECK([[bakery labelWith:taster error:&error] isEqualToString:@"wheat receipt"]);
    int32_t stepped = 0;
    CHECK([bakery steppedWith:taster result:&stepped error:&error] && stepped == 15);
    int32_t spared = 0;
    CHECK([bakery sparedWith:taster result:&spared error:&error] && spared == 20);
    int32_t retasted = 0;
    CHECK([bakery retastedWith:taster result:&retasted error:&error] && retasted == 12);
    int32_t maybe = 0;
    CHECK([bakery maybe:3 step:nil result:&maybe error:&error] && maybe == -1);
    TasksStep tens = ^BOOL(int32_t index, int32_t *value, NSError **failure) {
      (void)failure;
      *value = index * 10;
      return YES;
    };
    CHECK([bakery maybe:3 step:tens result:&maybe error:&error] && maybe == 60);
    CHECK([[bakery surveyedWith:taster error:&error] isEqualToString:@"60,<x"]);
    CHECK([[bakery trayedWith:taster error:&error] isEqualToString:@"oxy?axbxtxw!z!-"]);
    CHECK([[bakery glazedWith:taster error:&error] isEqualToString:@"vxt#mxnxk1k2"]);
    TasksSurvey sum = ^BOOL(int32_t count, TasksStep step, int32_t *value, NSError **failure) {
      int32_t total = 0;

      for (int32_t index = 1; index <= count; ++index) {
          int32_t stepped = 0;

          if (!step(index, &stepped, failure)) {
              return NO;
          }

          total += stepped;
      }

      *value = total;
      return YES;
    };
    int32_t surveyed = 0;
    CHECK([bakery survey:3 survey:sum result:&surveyed error:&error] && surveyed == 12);
    TasksBrand brand = ^TasksTransform _Nullable(NSString *prefix, NSError **failure) {
        (void)failure;
        return ^NSString *_Nullable(NSString *text, NSError **inner) {
            (void)inner;
            return [prefix stringByAppendingString:text];
        };
    };
    CHECK([[bakery brand:brand error:&error] isEqualToString:@"#a#b"]);
    TasksTransform shout = ^NSString *_Nullable(NSString *text, NSError **failure) {
        (void)failure;
        return [text stringByAppendingString:@"!"];
    };
    CHECK([[bakery load:[[TasksTray alloc] initWithName:@"objc" transform:shout spare:nil] error:&error] isEqualToString:@"a!"] && [[bakery reload:@"z" error:&error] isEqualToString:@"z!"]);
    TasksTray *tray = [bakery tray:@"#" error:&error];
    CHECK(tray != nil && [tray.transform(@"x", &error) isEqualToString:@"#x"] && [tray.spare(@"y", &error) isEqualToString:@"y?"]);
    TasksTransform one = ^NSString *_Nullable(NSString *text, NSError **failure) {
        (void)failure;
        return [@"1" stringByAppendingString:text];
    };
    CHECK([[bakery tally:@[ one, shout ] error:&error] isEqualToString:@"1xx!"]);
    NSArray<TasksTransform> *transforms = [bakery transforms:@[ @"a", @"b" ] error:&error];
    CHECK(transforms.count == 2 && [transforms[0](@"x", &error) isEqualToString:@"ax"] && [transforms[1](@"x", &error) isEqualToString:@"bx"]);
    CHECK([[bakery glaze:[TasksGlaze plain:@"p"] error:&error] isEqualToString:@"p"] && [[bakery glaze:[TasksGlaze spare:nil] error:&error] isEqualToString:@"-"] && [[bakery glaze:[TasksGlaze many:@[ one, shout ]] error:&error] isEqualToString:@"1xx!"]);
    CHECK([[bakery glaze:[TasksGlaze brushed:shout] error:&error] isEqualToString:@"a!"] && [[bakery reglaze:@"z" error:&error] isEqualToString:@"z!"]);
    TasksGlaze *glazeOf = [bakery glazeOf:@"#" error:&error];
    CHECK(glazeOf.tag == TasksGlazeTagBrushed && [glazeOf.brushed(@"x", &error) isEqualToString:@"#x"]);
    TasksTransform two = ^NSString *_Nullable(NSString *text, NSError **failure) {
        (void)failure;
        return [text stringByAppendingString:@"2"];
    };
    CHECK([[bakery board:@{@"b" : two, @"a" : one} error:&error] isEqualToString:@"1ab2"]);
    NSDictionary<NSString *, TasksTransform> *boards = [bakery boards:@[ @"m", @"n" ] error:&error];
    CHECK(boards.count == 2 && [boards[@"m"](@"x", &error) isEqualToString:@"mx"] && [boards[@"n"](@"x", &error) isEqualToString:@"nx"]);
    TasksTransformSpoilResult *attempted = [bakery attempt:@"t" error:&error];
    CHECK(attempted.isSuccess && [attempted.value(@"x", &error) isEqualToString:@"tx"] && ![bakery attempt:@"" error:&error].isSuccess);
    TasksStep times = [bakery multiplier:4 error:&error];
    int32_t multiplied = 0;
    CHECK(times != nil && times(5, &multiplied, &error) && multiplied == 20);

    __block TasksReceipt *inspected = nil;
    NSString *label = [bakery
        inspect:^NSString *(TasksReceipt *receipt, NSError **failure) {
          inspected = receipt;
          return [receipt labelWithError:failure];
        }
          error:&error];
    CHECK([label isEqualToString:@"rye"] && [[inspected labelWithError:&error] isEqualToString:@"rye"]);
    NSString *issued = [bakery
        issued:^TasksReceipt *(NSString *name, NSError **failure) {
          (void)name;
          (void)failure;
          return inspected;
        }
         error:&error];
    CHECK([issued isEqualToString:@"rye"]);
    int32_t late = 0;
    CHECK(taster.kept != nil && !taster.kept(1, &late, &error) && error != nil);
}

// Reads one item of a stream, waiting for its completion.
static id next(PolyGlueObjcStream *stream, NSError **error) {
    __block id item = nil;
    __block NSError *failure = nil;
    await(^(dispatch_semaphore_t done) {
      [stream nextWithCompletion:^(id value, NSError *nextError) {
        item = value;
        failure = nextError;
        dispatch_semaphore_signal(done);
      }];
    });
    *error = failure;
    return item;
}

static void checkStreams(TasksBakery *bakery) {
    NSError *error = nil;
    PolyGlueObjcStream<TasksOrder *> *loaves = [bakery loaves:3 error:&error];
    CHECK(loaves != nil);
    NSMutableArray<NSString *> *names = [NSMutableArray array];

    for (TasksOrder *loaf = next(loaves, &error); loaf != nil; loaf = next(loaves, &error)) {
        [names addObject:loaf.name];
    }

    CHECK(error == nil && [[names componentsJoinedByString:@","] isEqualToString:@"loaf 0,loaf 1,loaf 2"]);
    CHECK(next(loaves, &error) == nil && error == nil);

    // A reader that stops early cancels, which stops the producer and fails the waiting read.
    PolyGlueObjcStream<NSNumber *> *crumbs = [bakery crumbsWithError:&error];
    CHECK([next(crumbs, &error) longLongValue] == 0 && [next(crumbs, &error) longLongValue] == 1 && error == nil);
    [crumbs cancel];
    CHECK(next(crumbs, &error) == nil && error.code == PolyGlueStatusCancelled);
    BOOL stopped = NO;

    for (int attempt = 0; attempt < 1000 && !stopped; ++attempt) {
        CHECK([bakery crumbsStoppedWithResult:&stopped error:&error]);
        usleep(1000);
    }

    CHECK(stopped);

    PolyGlueObjcStream<NSNumber *> *burnt = [bakery burntWithError:&error];
    CHECK(next(burnt, &error) == nil && error.code == PolyGlueStatusProviderFailed && [error.localizedDescription isEqualToString:@"The bread burnt"] && [error.userInfo[PolyGlueObjcErrorPhaseKey] isEqualToString:@"provider"]);

    PolyGlueObjcStream<TasksReceipt *> *tickets = [bakery tickets:2 error:&error];
    TasksReceipt *first = next(tickets, &error);
    TasksReceipt *second = next(tickets, &error);
    CHECK(next(tickets, &error) == nil && error == nil);
    CHECK([[first labelWithError:&error] isEqualToString:@"ticket 0"] && [[second labelWithError:&error] isEqualToString:@"ticket 1"]);

    PolyGlueObjcStream *labels = [bakery labelsWithError:&error];
    CHECK([next(labels, &error) isEqual:@"rye"] && next(labels, &error) == [NSNull null] && next(labels, &error) == nil && error == nil);

    PolyGlueObjcStream *slips = [bakery slipsWithError:&error];
    CHECK([[next(slips, &error) labelWithError:&error] isEqualToString:@"slip"] && next(slips, &error) == [NSNull null] && next(slips, &error) == nil && error == nil);

    __block PolyGlueObjcStream<NSString *> *batch = nil;
    await(^(dispatch_semaphore_t done) {
      [bakery batch:2
          completion:^(PolyGlueObjcStream<NSString *> *result, NSError *batchError) {
            batch = result;
            CHECK(batchError == nil);
            dispatch_semaphore_signal(done);
          }];
    });
    CHECK([next(batch, &error) isEqualToString:@"batch 0"] && [next(batch, &error) isEqualToString:@"batch 1"] && next(batch, &error) == nil && error == nil);

    // Dropping a stream before reading it releases its source, so the producer stops too.
    @autoreleasepool {
        CHECK([bakery loaves:100 error:&error] != nil);
    }
}

// C++ reads the streams an Objective-C oven returns: items in order, an empty text, a failure with its status, and a cancellation that stops the producer block.
static void checkProducedStreams(TasksBakery *bakery) {
    NSError *error = nil;
    ObjcOven *oven = [[ObjcOven alloc] init];

    int64_t rolled = 0;
    CHECK([bakery rolled:oven result:&rolled error:&error] && rolled == 1234);
    CHECK([[bakery named:oven error:&error] isEqualToString:@"[rye][][bun]"]);

    int32_t spoiled = 0;
    CHECK([bakery spoiled:oven result:&spoiled error:&error] && spoiled == PolyGlueStatusInvalidState);

    int64_t total = 0;
    CHECK([bakery stopEarly:oven result:&total error:&error] && total == 6);

    // A producer that releases its deliver block without calling it ends the stream as a provider failure.
    int32_t dropped = 0;
    CHECK([bakery dropped:oven result:&dropped error:&error] && dropped == PolyGlueStatusProviderFailed);

    // A C++ reader that leaves cancels the Objective-C stream that waits for its next item.
    CHECK([bakery leave:oven error:&error]);
    NSError *left = nil;

    for (int attempt = 0; attempt < 1000 && left.code != PolyGlueStatusCancelled; ++attempt) {
        CHECK(next(oven.waiting, &left) == nil);
        usleep(1000);
    }

    CHECK(left.code == PolyGlueStatusCancelled);

    // The pump asks once ahead of demand, so the producer block runs at most four times and then never again.
    [NSThread sleepForTimeInterval:0.2];
    const NSInteger asked = oven.asked;
    [NSThread sleepForTimeInterval:0.2];
    CHECK(asked <= 4 && oven.asked == asked);
}

// A reference of a closed Objective-C fails with ClosedAttachment before it reaches C++.
static void refused(const char *what, NSError *error) {
    if (error == nil || error.code != PolyGlueStatusClosedAttachment) {
        fprintf(stderr, "%s after Objective-C closed: %ld\n", what, (long)error.code);
        abort();
    }
}

// Closing Objective-C ends every reference it still holds, and a later use attaches it again.
static void checkClosedCallers(void) {
    NSError *error = nil;
    int32_t value = 0;
    TasksBakery *bakery = [TasksBakery sharedWithError:&error];
    TasksBakery *service = [TasksBakeryService getWithError:&error];
    TasksStep times = [bakery multiplier:4 error:&error];
    PolyGlueObjcStream<TasksOrder *> *unread = [bakery loaves:2 error:&error];
    PolyGlueObjcStream<TasksOrder *> *reading = [bakery loaves:3 error:&error];
    CHECK(next(reading, &error) != nil && times(3, &value, &error) && value == 12 && [bakery restack:@"z" error:&error] != nil && error == nil);

    CHECK([PolyGlueObjcHost closeWithTimeoutMilliseconds:5000 error:&error]);
    CHECK([bakery restack:@"z" error:&error] == nil);
    refused("A proxy", error);
    error = nil;
    CHECK([service restack:@"z" error:&error] == nil);
    refused("A service", error);
    error = nil;
    (void)times(3, &value, &error);
    refused("A callback", error);

    __block NSError *failure = nil;
    await(^(dispatch_semaphore_t done) {
      [bakery count:[[TasksOrder alloc] initWithName:@"a" size:3]
          completion:^(int32_t result, NSError *late) {
            (void)result;
            failure = late;
            dispatch_semaphore_signal(done);
          }];
    });
    refused("An async call", failure);
    error = nil;
    (void)next(unread, &error);
    refused("An unread stream", error);
    error = nil;
    (void)next(reading, &error);
    refused("An open stream", error);

    error = nil;
    CHECK([[TasksBakery sharedWithError:&error] multiplier:4 error:&error] != nil && error == nil);
    (void)[bakery restack:@"z" error:&error];
    refused("An earlier reference of a later use", error);
}

int main(void) {
    @autoreleasepool {
        checkClosedCallers();
        CHECK([TasksRefusals refusesEndedReferences]);

        NSError *error = nil;
        TasksBakery *bakery = [TasksBakery sharedWithError:&error];
        CHECK(bakery != nil);

        checkCompletions(bakery);
        checkCallbacks(bakery);
        checkStreams(bakery);
        checkProducedStreams(bakery);

        CHECK([TasksBatcherService set:[[ObjcBatcher alloc] init] error:&error]);
        int64_t batched = 0;
        CHECK([bakery batchedWithResult:&batched error:&error] && batched == 600);
        int32_t kneaded = 0;
        CHECK([bakery kneadedWithResult:&kneaded error:&error] && kneaded == 60);
        CHECK([[bakery awaitedWithError:&error] isEqualToString:@"pacing,lineup,<bun>,-1,12"]);
        __block TasksStep paced = nil;
        await(^(dispatch_semaphore_t done) {
          [bakery pacing:2
              completion:^(TasksStep result, NSError *failure) {
                CHECK(failure == nil);
                paced = result;
                dispatch_semaphore_signal(done);
              }];
        });
        int32_t doubled = 0;
        CHECK(paced != nil && paced(4, &doubled, &error) && doubled == 8);
        __block NSString *named = nil;
        await(^(dispatch_semaphore_t done) {
          [bakery name:^NSString *_Nullable(NSString *text, NSError **failure) {
            (void)failure;
            return [NSString stringWithFormat:@"<%@>", text];
          }
              text:@"loaf"
              completion:^(NSString *result, NSError *failure) {
                CHECK(failure == nil);
                named = result;
                dispatch_semaphore_signal(done);
              }];
        });
        CHECK([named isEqualToString:@"<loaf>"]);
        __block int32_t absent = 0;
        __block int32_t present = 0;
        await(^(dispatch_semaphore_t done) {
          [bakery probe:3
                   step:nil
             completion:^(int32_t result, NSError *failure) {
               CHECK(failure == nil);
               absent = result;
               dispatch_semaphore_signal(done);
             }];
        });
        await(^(dispatch_semaphore_t done) {
          [bakery probe:3
                   step:^BOOL(int32_t index, int32_t *result, NSError **failure) {
                     (void)failure;
                     *result = index;
                     return YES;
                   }
             completion:^(int32_t result, NSError *failure) {
               CHECK(failure == nil);
               present = result;
               dispatch_semaphore_signal(done);
             }];
        });
        CHECK(absent == -1 && present == 6);
        __block NSString *stacked = nil;
        TasksTray *tray = [[TasksTray alloc] initWithName:@"objc"
                                                transform:^NSString *_Nullable(NSString *text, NSError **failure) {
                                                  (void)failure;
                                                  return [text stringByAppendingString:@"!"];
                                                }
                                                    spare:nil];
        await(^(dispatch_semaphore_t done) {
          [bakery stack:tray
              completion:^(NSString *result, NSError *failure) {
                CHECK(failure == nil);
                stacked = result;
                dispatch_semaphore_signal(done);
              }];
        });
        CHECK([stacked isEqualToString:@"a!"] && [[bakery restack:@"z" error:&error] isEqualToString:@"z!"]);
        __block int32_t proofed = 0;
        __block NSError *proofFailure = nil;
        await(^(dispatch_semaphore_t done) {
          [bakery proof:3
              step:^BOOL(int32_t index, int32_t *result, NSError **failure) {
                (void)failure;
                CHECK(![NSThread isMainThread]);
                *result = index * index;
                return YES;
              }
              completion:^(int32_t result, NSError *error) {
                proofed = result;
                proofFailure = error;
                dispatch_semaphore_signal(done);
              }];
        });
        CHECK(proofed == 14 && proofFailure == nil);
        CHECK([TasksBatcherService clearWithError:&error]);

        CHECK([TasksBakerService set:[[ObjcBaker alloc] init] error:&error]);
        int32_t served = 0;
        CHECK([bakery serveWithResult:&served error:&error] && served == 7);
        CHECK([TasksBakerService clearWithError:&error]);

        // C++ awaits a baker passed as a reference, and a baker it hands back still completes its async operations.
        ObjcBaker *baker = [[ObjcBaker alloc] init];
        CHECK([bakery served:baker result:&served error:&error] && served == 7);
        id<TasksBaker> handed = [bakery hand:baker error:&error];
        CHECK(handed != nil);
        __block int32_t baked = 0;
        await(^(dispatch_semaphore_t done) {
          [handed bake:[[TasksOrder alloc] initWithName:@"b" size:5]
              completion:^(int32_t result, NSError *failure) {
                CHECK(failure == nil);
                baked = result;
                dispatch_semaphore_signal(done);
              }];
        });
        CHECK(baked == 10);
        CHECK([TasksBakeryService clearWithError:&error]);
    }

    @autoreleasepool {
        printf("Objective-C async, callbacks and streams passed\n");
    }

    return 0;
}
