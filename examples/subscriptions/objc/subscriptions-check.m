#import <polyglue/objc/error.h>
#import "subscriptions-battery-listener.h"
#import "subscriptions-battery-monitor.h"
#import "subscriptions-battery-subscription.h"
#import "subscriptions-level-auditor.h"
#import "subscriptions-level-check.h"
#import "subscriptions-level-exchange.h"
#import "subscriptions-level-feed.h"
#import "subscriptions-level-mark.h"
#import "subscriptions-level-meter.h"
#import "subscriptions-level-rule.h"
#import "subscriptions-level-subscription.h"
#import "subscriptions-level-unit.h"
#import "subscriptions-news-feed.h"
#import "subscriptions-reader.h"
#import "subscriptions-subscription.h"
#import <Foundation/Foundation.h>

#import "objc-limit-auditor.h"
#import "objc-neighbor.h"
#import "objc-reader.h"
#import "objc-slow-listener.h"

// Returns a listener that appends each level it receives to the array.
static SubscriptionsBatteryListener recorder(NSMutableArray<NSNumber *> *levels) {
    return ^BOOL(int32_t level, NSError **failure) {
      (void)failure;
      [levels addObject:@(level)];
      return YES;
    };
}

// The slot keeps only the last listener, each subscription is independent and closing the monitor ends them all.
static BOOL checkListeners(NSError **error) {
    SubscriptionsBatteryMonitor *monitor = [SubscriptionsBatteryMonitor createWithError:error];
    NSMutableArray<NSNumber *> *first = [NSMutableArray array];
    NSMutableArray<NSNumber *> *second = [NSMutableArray array];
    int32_t toFirst = 0;
    int32_t toSecond = 0;
    int32_t toNobody = 0;

    if (monitor == nil || ![monitor setListener:recorder(first) error:error] || ![monitor report:10 result:&toFirst error:error] || ![monitor setListener:recorder(second) error:error] || ![monitor report:20 result:&toSecond error:error]) {
        return NO;
    }

    if (![monitor setListener:nil error:error] || ![monitor setListener:nil error:error] || ![monitor report:30 result:&toNobody error:error]) {
        return NO;
    }

    if (toFirst != 1 || toSecond != 1 || toNobody != 0 || ![first isEqualToArray:@[ @10 ]] || ![second isEqualToArray:@[ @20 ]]) {
        return NO;
    }

    NSMutableArray<NSNumber *> *alpha = [NSMutableArray array];
    NSMutableArray<NSNumber *> *beta = [NSMutableArray array];
    SubscriptionsBatterySubscription *one = [monitor subscribe:recorder(alpha) error:error];
    SubscriptionsBatterySubscription *two = [monitor subscribe:recorder(beta) error:error];
    int32_t toBoth = 0;
    int32_t toBeta = 0;
    BOOL oneActive = YES;
    BOOL twoActive = NO;

    if (one == nil || two == nil || ![monitor report:40 result:&toBoth error:error] || ![one cancelWithError:error] || ![one cancelWithError:error] || ![one activeWithResult:&oneActive error:error] || ![two activeWithResult:&twoActive error:error] || ![monitor report:50 result:&toBeta error:error]) {
        return NO;
    }

    if (toBoth != 2 || oneActive || !twoActive || toBeta != 1 || ![alpha isEqualToArray:@[ @40 ]] || ![beta isEqualToArray:@[ @40, @50 ]]) {
        return NO;
    }

    BOOL ended = YES;
    int32_t afterClose = -1;

    if (![monitor closeWithError:error] || ![two activeWithResult:&ended error:error] || ![monitor report:60 result:&afterClose error:error]) {
        return NO;
    }

    return !ended && afterClose == 0 && [beta isEqualToArray:@[ @40, @50 ]];
}

// Starts one async operation and waits for its completion, whose error it returns.
static NSError *finish(void (^start)(void (^completion)(NSError *_Nullable error))) {
    dispatch_semaphore_t finished = dispatch_semaphore_create(0);
    __block NSError *failure = nil;
    start(^(NSError *_Nullable error) {
      failure = error;
      dispatch_semaphore_signal(finished);
    });
    dispatch_semaphore_wait(finished, DISPATCH_TIME_FOREVER);
    return failure;
}

// The feed waits for every listener before the next level, so none is lost, repeated or delivered twice at once.
static BOOL deliverEveryLevel(NSError **error) {
    SubscriptionsLevelFeed *feed = [SubscriptionsLevelFeed create:8 error:error];
    ObjcSlowListener *slot = [[ObjcSlowListener alloc] initWithRefuses:NO];
    ObjcSlowListener *other = [[ObjcSlowListener alloc] initWithRefuses:NO];
    ObjcSlowListener *refusing = [[ObjcSlowListener alloc] initWithRefuses:YES];
    __block SubscriptionsLevelSubscription *subscription = nil;

    if (feed == nil || finish(^(void (^done)(NSError *)) {
                         [feed setListener:slot completion:done];
                       }) != nil) {
        return NO;
    }

    NSError *refused = finish(^(void (^done)(NSError *)) {
      [feed subscribe:other
           completion:^(SubscriptionsLevelSubscription *_Nullable result, NSError *_Nullable failure) {
             subscription = result;
             done(failure);
           }];
    });

    dispatch_group_t published = dispatch_group_create();
    NSMutableArray<NSNumber *> *counts = [NSMutableArray array];

    for (int32_t level = 1; level <= 3; ++level) {
        dispatch_group_enter(published);
        [feed publish:level
            completion:^(int32_t result, NSError *_Nullable failure) {
              @synchronized(counts) {
                  [counts addObject:failure == nil ? @(result) : @(-1)];
              }
              dispatch_group_leave(published);
            }];
    }

    dispatch_group_wait(published, DISPATCH_TIME_FOREVER);
    NSArray<NSNumber *> *expected = @[ @1, @2, @3 ];

    if (refused != nil || subscription == nil || ![counts isEqualToArray:@[ @2, @2, @2 ]] || ![slot.levels isEqualToArray:expected] || ![other.levels isEqualToArray:expected] || slot.overlapped || other.overlapped) {
        return NO;
    }

    NSError *replaced = finish(^(void (^done)(NSError *)) {
      [feed setListener:refusing completion:done];
    });
    NSError *failed = finish(^(void (^done)(NSError *)) {
      [feed publish:4
          completion:^(int32_t result, NSError *_Nullable failure) {
            (void)result;
            done(failure);
          }];
    });

    if (replaced != nil || failed.code != PolyGlueStatusProviderFailed || ![refusing.levels isEqualToArray:@[ @4 ]] || ![other.levels.lastObject isEqualToNumber:@4]) {
        return NO;
    }

    __block int32_t nobody = -1;
    BOOL active = YES;
    NSError *cleared = finish(^(void (^done)(NSError *)) {
      [feed setListener:nil completion:done];
    });
    NSError *cancelled = finish(^(void (^done)(NSError *)) {
      [subscription cancelWithCompletion:done];
    });
    NSError *again = finish(^(void (^done)(NSError *)) {
      [subscription cancelWithCompletion:done];
    });
    NSError *silent = finish(^(void (^done)(NSError *)) {
      [feed publish:5
          completion:^(int32_t result, NSError *_Nullable failure) {
            nobody = result;
            done(failure);
          }];
    });

    if (cleared != nil || cancelled != nil || again != nil || silent != nil || nobody != 0 || ![subscription activeWithResult:&active error:error] || active || slot.levels.count != 3) {
        return NO;
    }

    return finish(^(void (^done)(NSError *)) {
             [feed closeWithCompletion:done];
           }) == nil;
}

// Starts one async operation that answers yes or no, and waits for the answer. A failure answers no and keeps its error.
static BOOL answer(NSError **error, void (^start)(void (^completion)(BOOL result, NSError *_Nullable error))) {
    __block BOOL answered = NO;
    NSError *failure = finish(^(void (^done)(NSError *)) {
      start(^(BOOL result, NSError *_Nullable failed) {
        answered = result;
        done(failed);
      });
    });

    if (error != NULL) {
        *error = failure;
    }

    return failure == nil && answered;
}

// The meter asks a block about the next level only after the answer to the one before it.
static BOOL measureInOrder(NSError **error) {
    SubscriptionsLevelMeter *meter = [SubscriptionsLevelMeter createWithError:error];
    ObjcSlowListener *listener = [[ObjcSlowListener alloc] initWithRefuses:NO];
    __block int32_t safe = 0;

    if (meter == nil) {
        return NO;
    }

    NSError *failure = finish(^(void (^done)(NSError *)) {
      [meter measure:5
          check:^(int32_t level, void (^completion)(BOOL result, NSError *_Nullable error)) {
            [listener receive:level
                   completion:^(NSError *_Nullable failed) {
                     completion(level <= 3, failed);
                   }];
          }
          completion:^(int32_t result, NSError *_Nullable failed) {
            safe = result;
            done(failed);
          }];
    });
    NSError *offline = finish(^(void (^done)(NSError *)) {
      [meter measure:1
          check:^(int32_t level, void (^completion)(BOOL result, NSError *_Nullable error)) {
            (void)level;
            completion(NO, [NSError errorWithDomain:@"Sensor" code:1 userInfo:@{NSLocalizedDescriptionKey : @"The sensor is offline"}]);
          }
          completion:^(int32_t result, NSError *_Nullable failed) {
            (void)result;
            done(failed);
          }];
    });
    NSArray<NSNumber *> *expected = @[ @1, @2, @3, @4, @5 ];
    return failure == nil && safe == 3 && [listener.levels isEqualToArray:expected] && !listener.overlapped && offline.code == PolyGlueStatusProviderFailed;
}

// Every place that holds a check asks it, and Objective-C asks the ones that C++ hands over.
static BOOL askEveryCheck(NSError **error) {
    SubscriptionsLevelMeter *meter = [SubscriptionsLevelMeter createWithError:error];
    SubscriptionsLevelCheck safe = ^(int32_t level, void (^completion)(BOOL result, NSError *_Nullable error)) {
      (void)level;
      completion(YES, nil);
    };
    SubscriptionsLevelCheck unsafe = ^(int32_t level, void (^completion)(BOOL result, NSError *_Nullable error)) {
      (void)level;
      completion(NO, nil);
    };
    SubscriptionsLevelCheck later = ^(int32_t level, void (^completion)(BOOL result, NSError *_Nullable error)) {
      dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_MSEC), dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion(level == 1, nil);
      });
    };

    if (![SubscriptionsLevelUnitPercent isEqualToString:@"%"] || ![SubscriptionsLevelUnitMilliVolt isEqualToString:@"mV \"raw\""] || SubscriptionsLevelMarkUnknown != -1 || SubscriptionsLevelMarkPercent != -100 || !SubscriptionsLevelMarkStrict || SubscriptionsLevelAuditorFirstLevel != 1 || SubscriptionsLevelMeterLastLevel != 100) {
        return NO;
    }

    if (meter == nil || ![meter begin:1 check:later error:error]) {
        return NO;
    }

    BOOL outcome = answer(error, ^(void (^done)(BOOL, NSError *)) {
      [meter outcomeWithCompletion:done];
    });
    BOOL keeps = [meter keep:safe error:error];
    BOOL kept = answer(error, ^(void (^done)(BOOL, NSError *)) {
      [meter recheck:1 completion:done];
    });
    BOOL drops = [meter keep:nil error:error];
    NSError *forgotten = nil;
    BOOL dropped = !answer(&forgotten, ^(void (^done)(BOOL, NSError *)) {
      [meter recheck:1 completion:done];
    });

    if (!outcome || !keeps || !kept || !drops || !dropped || forgotten != nil) {
        return NO;
    }

    __block NSString *note = nil;
    NSError *noted = finish(^(void (^done)(NSError *)) {
      [meter annotate:7
          note:^(int32_t level, NSString *unit, void (^completion)(NSString *_Nullable result, NSError *_Nullable error)) {
            completion([NSString stringWithFormat:@"%d%@", level, unit], nil);
          }
          completion:^(NSString *_Nullable result, NSError *_Nullable failed) {
            note = result;
            done(failed);
          }];
    });

    SubscriptionsLevelCheck limit = [meter limit:2 error:error];

    if (noted != nil || ![note isEqualToString:@"7%"] || limit == nil) {
        return NO;
    }

    BOOL within = answer(error, ^(void (^done)(BOOL, NSError *)) {
      limit(2, done);
    });
    NSError *asked = nil;
    BOOL above = answer(&asked, ^(void (^done)(BOOL, NSError *)) {
      limit(3, done);
    });
    BOOL backup = answer(error, ^(void (^done)(BOOL, NSError *)) {
      [meter apply:[[SubscriptionsLevelRule alloc] initWithName:@"backup" check:unsafe backup:safe] completion:done];
    });
    NSError *applied = nil;
    BOOL strict = answer(&applied, ^(void (^done)(BOOL, NSError *)) {
      [meter apply:[[SubscriptionsLevelRule alloc] initWithName:@"strict" check:unsafe backup:nil] completion:done];
    });
    BOOL inspected = answer(error, ^(void (^done)(BOOL, NSError *)) {
      [meter inspect:[[ObjcLimitAuditor alloc] init] limit:1 completion:done];
    });
    BOOL exchanged = answer(error, ^(void (^done)(BOOL, NSError *)) {
      [meter exchange:^(id<SubscriptionsLevelAuditor> auditor, SubscriptionsLevelCheck check, void (^completion)(SubscriptionsLevelCheck _Nullable result, NSError *_Nullable error)) {
        [auditor audit:check
            completion:^(BOOL first, NSError *_Nullable failed) {
              completion(^(int32_t level, void (^found)(BOOL result, NSError *_Nullable error)) {
                found(first && level == 2, nil);
              },
                         failed);
            }];
      }
            completion:done];
    });
    __block int32_t tally = 0;
    __block int32_t measured = 0;
    NSError *tallied = finish(^(void (^done)(NSError *)) {
      [meter tally:@[ safe, unsafe, limit ]
          completion:^(int32_t result, NSError *_Nullable failed) {
            tally = result;
            done(failed);
          }];
    });
    NSError *passed = finish(^(void (^done)(NSError *)) {
      [meter measure:5
               check:limit
          completion:^(int32_t result, NSError *_Nullable failed) {
            measured = result;
            done(failed);
          }];
    });
    return within && !above && asked == nil && backup && !strict && applied == nil && inspected && exchanged && tallied == nil && tally == 2 && passed == nil && measured == 2;
}

// Objective-C passes its reader inside a record and an optional, and gets readers back from C++.
int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        SubscriptionsNewsFeed *feed = [SubscriptionsNewsFeed createWithError:&error];
        ObjcReader *reader = [[ObjcReader alloc] init];
        ObjcReader *fallback = [[ObjcReader alloc] init];
        SubscriptionsSubscription *subscription = [[SubscriptionsSubscription alloc] initWithTopic:@"news" reader:reader];
        int32_t subscribed = 0;
        int32_t published = 0;

        if (feed == nil || ![feed subscribe:subscription fallback:fallback result:&subscribed error:&error] || ![feed publish:@"weather" result:&published error:&error]) {
            return EXIT_FAILURE;
        }

        if (subscribed != 2 || published != 2 || ![reader.topics isEqualToArray:@[ @"weather" ]] || ![fallback.topics isEqualToArray:@[ @"weather" ]]) {
            return EXIT_FAILURE;
        }

        id<SubscriptionsReader> latest = nil;

        if (![feed latestWithResult:&latest error:&error] || latest == nil || ![latest read:@"direct" error:&error] || ![fallback.topics isEqualToArray:@[ @"weather", @"direct" ]]) {
            return EXIT_FAILURE;
        }

        SubscriptionsSubscription *returned = [feed lend:[[ObjcNeighbor alloc] init] topic:@"comics" error:&error];

        if (returned == nil || ![returned.topic isEqualToString:@"comics"] || ![returned.reader read:@"again" error:&error]) {
            return EXIT_FAILURE;
        }

        if (!checkListeners(&error) || !deliverEveryLevel(&error) || !measureInOrder(&error) || !askEveryCheck(&error)) {
            return EXIT_FAILURE;
        }

        printf("Objective-C nested references passed\n");
    }

    return EXIT_SUCCESS;
}
