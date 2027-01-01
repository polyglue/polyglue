@import BlockingObjc;

#import <polyglue/objc/error.h>
#import <polyglue/objc/service-registry.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

/* Objective-C closes while C++ is blocked inside a call that holds a block. The close waits, the late block never runs, and the blocked call returns with the failure. */
static void verifyClose(BlkBlockingHttpClient *client, NSString *server) {
    __block int32_t reports = 0;
    __block NSInteger blocked = PolyGlueStatusOk;
    dispatch_semaphore_t finished = dispatch_semaphore_create(0);

    NSThread *worker = [[NSThread alloc] initWithBlock:^{
        NSError *workerError = nil;
        BOOL accepted = NO;
        BOOL returned = [client requestReporting:[server stringByAppendingString:@"/hold"]
                                          report:^BOOL(int32_t status, BOOL *result, NSError **failure) {
                                            (void)status;
                                            (void)failure;
                                            reports += 1;
                                            *result = YES;
                                            return YES;
                                          }
                                          result:&accepted
                                           error:&workerError];
        blocked = returned ? PolyGlueStatusOk : workerError.code;
        dispatch_semaphore_signal(finished);
    }];
    [worker start];

    NSError *error = nil;
    CHECK([client requestBlocking:[server stringByAppendingString:@"/held"] error:&error] != nil);
    CHECK(![PolyGlueServiceRegistry closeWithTimeoutMilliseconds:50 error:&error] && error.code == PolyGlueStatusDrainPending);
    error = nil;
    /* A closing Objective-C starts no call, so Foundation releases the held request. */
    CHECK([client requestBlocking:[server stringByAppendingString:@"/release"] error:&error] == nil && error.code == PolyGlueStatusClosedAttachment);
    CHECK([NSData dataWithContentsOfURL:[NSURL URLWithString:[server stringByAppendingString:@"/release"]]] != nil);
    dispatch_semaphore_wait(finished, DISPATCH_TIME_FOREVER);
    CHECK(blocked == PolyGlueStatusClosedAttachment && reports == 0);
    CHECK([PolyGlueServiceRegistry closeWithTimeoutMilliseconds:5000 error:&error]);

    // The next client attaches Objective-C again. It closes Objective-C from inside its own call, which ends at the time limit instead of waiting for itself.
    BOOL accepted = NO;
    client = [BlkBlockingHttpClient createWithError:&error];
    CHECK([client requestReporting:[server stringByAppendingString:@"/hello"]
                            report:^BOOL(int32_t status, BOOL *result, NSError **failure) {
                              (void)failure;
                              NSError *closing = nil;
                              *result = status == 200 && ![PolyGlueServiceRegistry closeWithTimeoutMilliseconds:50 error:&closing] && closing.code == PolyGlueStatusDrainPending;
                              return YES;
                            }
                            result:&accepted
                             error:&error] &&
          accepted);
    CHECK([PolyGlueServiceRegistry closeWithTimeoutMilliseconds:5000 error:&error]);
}

/* Calls the blocking client from an application-owned NSThread while the main thread keeps a heartbeat. The fixture delays its reply by 0.3 seconds, so the heartbeat proves the main thread never waited on the request. */
int main(int argc, char **argv) {
    @autoreleasepool {
        CHECK(argc == 2);
        NSString *url = [NSString stringWithFormat:@"http://127.0.0.1:%s/delay", argv[1]];
        NSError *error = nil;
        BlkBlockingHttpClient *client = [BlkBlockingHttpClient createWithError:&error];
        uint64_t mainThread = 0;
        CHECK(client != nil && [BlkNativeThread currentWithResult:&mainThread error:&error]);

        __block BlkBlockingReply *reply = nil;
        __block uint64_t before = 0;
        __block uint64_t after = 0;
        NSCondition *finished = [NSCondition new];
        __block BOOL done = NO;

        NSThread *worker = [[NSThread alloc] initWithBlock:^{
            NSError *workerError = nil;
            CHECK([BlkNativeThread currentWithResult:&before error:&workerError]);
            BlkBlockingReply *received = [client requestBlocking:url error:&workerError];
            CHECK([BlkNativeThread currentWithResult:&after error:&workerError]);
            [finished lock];
            reply = received;
            done = YES;
            [finished unlock];
        }];
        [worker start];

        int heartbeats = 0;
        BOOL waiting = YES;

        while (waiting) {
            ++heartbeats;
            [NSThread sleepForTimeInterval:0.01];
            [finished lock];
            waiting = !done;
            [finished unlock];
        }

        CHECK(reply != nil && reply.status == 200 && [reply.body isEqualToData:[@"late" dataUsingEncoding:NSUTF8StringEncoding]]);
        CHECK(reply.thread == before && after == before && before != mainThread && heartbeats >= 3);

        error = nil;
        CHECK([client requestBlocking:@"http://127.0.0.1:1/delay" error:&error] == nil);
        CHECK([error.domain isEqualToString:PolyGlueErrorDomain] && error.code == PolyGlueStatusProviderFailed && [error.localizedDescription isEqualToString:@"The connection was refused"]);
        verifyClose(client, [NSString stringWithFormat:@"http://127.0.0.1:%s", argv[1]]);
        puts("Objective-C blocking worker passed");
    }

    return 0;
}
