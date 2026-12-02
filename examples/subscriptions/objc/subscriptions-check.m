#import <Foundation/Foundation.h>

#import "objc-neighbor.h"
#import "objc-reader.h"
#import "subscriptions-objc.h"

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

        printf("Objective-C nested references passed\n");
    }

    return EXIT_SUCCESS;
}
