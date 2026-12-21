#import <Foundation/Foundation.h>

#import "objc-neighbor.h"
#import "objc-reader.h"
#import "subscriptions-objc.h"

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

        if (!checkListeners(&error)) {
            return EXIT_FAILURE;
        }

        printf("Objective-C nested references passed\n");
    }

    return EXIT_SUCCESS;
}
