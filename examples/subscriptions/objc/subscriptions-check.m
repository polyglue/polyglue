#import <Foundation/Foundation.h>

#import "objc-echo.h"
#import "objc-listener.h"
#import "polyglue-objc.h"

// Objective-C passes its listener inside a record and an optional, and reads listeners back from C++.
int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        PolyGlueSubscriptionsHub *hub = [PolyGlueSubscriptionsHub createWithError:&error];
        ObjcListener *listener = [[ObjcListener alloc] init];
        ObjcListener *fallback = [[ObjcListener alloc] init];
        PolyGlueSubscriptionsSubscription *subscription = [[PolyGlueSubscriptionsSubscription alloc] initWithTopic:@"news" listener:listener];
        int32_t subscribed = 0;
        int32_t published = 0;

        if (hub == nil || ![hub subscribe:subscription fallback:fallback result:&subscribed error:&error] || ![hub publish:@"weather" result:&published error:&error]) {
            return EXIT_FAILURE;
        }

        if (subscribed != 2 || published != 2 || ![listener.topics isEqualToArray:@[ @"weather" ]] || ![fallback.topics isEqualToArray:@[ @"weather" ]]) {
            return EXIT_FAILURE;
        }

        id<PolyGlueSubscriptionsListener> latest = nil;

        if (![hub latestWithResult:&latest error:&error] || latest == nil || ![latest heard:@"direct" error:&error] || ![fallback.topics isEqualToArray:@[ @"weather", @"direct" ]]) {
            return EXIT_FAILURE;
        }

        PolyGlueSubscriptionsSubscription *echoed = [hub echo:[[ObjcEcho alloc] init] topic:@"echo" error:&error];

        if (echoed == nil || ![echoed.topic isEqualToString:@"echo"] || ![echoed.listener heard:@"again" error:&error]) {
            return EXIT_FAILURE;
        }

        printf("Objective-C nested references passed\n");
    }

    return EXIT_SUCCESS;
}
