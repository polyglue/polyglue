@import BlockingObjc;

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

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
        CHECK(reply.thread == before && after == before && before != mainThread && heartbeats >= 10);

        error = nil;
        CHECK([client requestBlocking:@"http://127.0.0.1:1/delay" error:&error] == nil);
        CHECK([error.domain isEqualToString:PolyGlueObjcErrorDomain] && error.code == PolyGlueStatusProviderFailed && [error.localizedDescription isEqualToString:@"The connection was refused"]);
        puts("Objective-C blocking worker passed");
    }

    return 0;
}
