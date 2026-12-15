#import "objc-http-transport.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

/* C++ drives the fixture cases through the Objective-C transport in the service slot. The fixture's port is the only argument, and the main thread only waits for the final result. */
int main(int argc, char **argv) {
    @autoreleasepool {
        CHECK(argc == 2);
        int32_t port = (int32_t)atoi(argv[1]);
        NSError *error = nil;
        CHECK([TptHttpTransportService set:[ObjcHttpTransport new] error:&error] && error == nil);

        __block NSString *cases = nil;
        __block NSError *failure = nil;
        dispatch_semaphore_t finished = dispatch_semaphore_create(0);
        [TptTransportFixture verify:port completion:^(NSString *result, NSError *verifyError) {
            cases = result;
            failure = verifyError;
            dispatch_semaphore_signal(finished);
        }];
        CHECK(dispatch_semaphore_wait(finished, dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC)) == 0);

        if (failure != nil) {
            fprintf(stderr, "%s\n", failure.localizedDescription.UTF8String);
        }

        CHECK(failure == nil && cases != nil);
        CHECK([TptHttpTransportService clearWithError:&error]);
        printf("Objective-C HTTP transport passed: %s\n", cases.UTF8String);
    }

    return 0;
}
