#import <polyglue/objc/error.h>
#import <polyglue/objc/service-registry.h>
#import "transport-http-reply.h"
#import "transport-http-request.h"
#import "transport-http-transport.h"
#import "transport-transport-fixture.h"
#import "objc-http-transport.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

/* Waits for one completion on the main thread, which has nothing else to do. */
static void await(dispatch_semaphore_t finished) {
    CHECK(dispatch_semaphore_wait(finished, dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC)) == 0);
}

/* The call copies its arguments before it returns, so a later change of the data never reaches the transport. */
static void verifyCapture(int32_t port) {
    dispatch_semaphore_t finished = dispatch_semaphore_create(0);
    __block NSData *echoed = nil;
    NSError *error = nil;
    NSMutableData *body = [NSMutableData dataWithBytes:"abc" length:3];
    TptHttpRequest *request = [[TptHttpRequest alloc] initWithUrl:[NSString stringWithFormat:@"http://127.0.0.1:%d/echo", port] method:@"POST" headers:@[]];
    id<TptHttpTransport> transport = [PolyGlueServiceRegistry get:@protocol(TptHttpTransport) error:&error];
    CHECK(transport != nil);

    [transport fetch:request body:body completion:^(TptHttpReply *result, NSError *failure) {
        (void)failure;
        echoed = result.body;
        dispatch_semaphore_signal(finished);
    }];
    [body resetBytesInRange:NSMakeRange(0, 3)];
    await(finished);
    CHECK([echoed isEqualToData:[@"abc" dataUsingEncoding:NSUTF8StringEncoding]]);
}

/* Objective-C closes while one of its fetches is in flight. The C++ transport that took its place answers meanwhile, and the fetch still ends with its reply. */
static void verifyReplacement(ObjcHttpTransport *transport, int32_t port) {
    dispatch_semaphore_t finished = dispatch_semaphore_create(0);
    __block NSString *text = nil;
    void (^receive)(NSString *, NSError *) = ^(NSString *result, NSError *error) {
        text = error == nil ? result : error.localizedDescription;
        dispatch_semaphore_signal(finished);
    };

    [TptTransportFixture replaceDuringFetch:port completion:^(NSError *error) {
        receive(@"replaced", error);
    }];
    await(finished);
    CHECK([text isEqualToString:@"replaced"]);

    NSError *closing = nil;
    CHECK(![PolyGlueServiceRegistry closeWithTimeoutMilliseconds:50 error:&closing] && closing.code == PolyGlueStatusDrainPending);

    [TptTransportFixture fetchText:@"replacement" completion:receive];
    await(finished);
    CHECK([text isEqualToString:@"replacement"]);

    NSString *release = [NSString stringWithFormat:@"http://127.0.0.1:%d/release", port];
    [transport fetch:[[TptHttpRequest alloc] initWithUrl:release method:@"GET" headers:@[]] body:nil completion:^(TptHttpReply *result, NSError *error) {
        receive(result == nil ? nil : @"released", error);
    }];
    await(finished);
    CHECK([text isEqualToString:@"released"]);

    [TptTransportFixture finishFetchWithCompletion:receive];
    await(finished);
    CHECK([text isEqualToString:@"held"]);

    NSError *error = nil;
    CHECK([PolyGlueServiceRegistry closeWithTimeoutMilliseconds:5000 error:&error]);
}

/* C++ drives the fixture cases through the Objective-C transport in the service slot. The fixture's port is the only argument, and the main thread only waits for the final result. */
int main(int argc, char **argv) {
    @autoreleasepool {
        CHECK(argc == 2);
        int32_t port = (int32_t)atoi(argv[1]);
        NSError *error = nil;
        ObjcHttpTransport *transport = [ObjcHttpTransport new];
        CHECK([PolyGlueServiceRegistry set:@protocol(TptHttpTransport) object:transport error:&error] && error == nil);

        __block NSString *cases = nil;
        __block NSError *failure = nil;
        dispatch_semaphore_t finished = dispatch_semaphore_create(0);
        [TptTransportFixture verify:port completion:^(NSString *result, NSError *verifyError) {
            cases = result;
            failure = verifyError;
            dispatch_semaphore_signal(finished);
        }];
        await(finished);

        if (failure != nil) {
            fprintf(stderr, "%s\n", failure.localizedDescription.UTF8String);
        }

        CHECK(failure == nil && cases != nil);
        verifyCapture(port);
        verifyReplacement(transport, port);
        printf("Objective-C HTTP transport passed: %s\n", cases.UTF8String);
    }

    return 0;
}
