
#import <polyglue/objc/async-call.h>
#import <polyglue/objc/error.h>
#import "downloads-downloader.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

// Each completion arrives on a global queue, so the check waits for it with a semaphore.
static void await(void (^start)(dispatch_semaphore_t done)) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    start(done);
    CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
}

// With the cancellable setting, a started call cancels only its own operation, and the completion still runs exactly once.
static void checkStartedCalls(DownloadsDownloader *downloader) {
    __block NSError *failure = nil;
    __block int count = 0;
    await(^(dispatch_semaphore_t done) {
        PolyGlueAsyncCall *call = [downloader startHoldWithCompletion:^(int32_t result, NSError *error) {
            (void)result;
            failure = error;
            count += 1;
            dispatch_semaphore_signal(done);
        }];
        [call cancel];
        [call cancel];
    });
    CHECK(failure.code == PolyGlueStatusCancelled && count == 1);

    __block int32_t received = 0;
    __block PolyGlueAsyncCall *finished = nil;
    await(^(dispatch_semaphore_t done) {
        finished = [downloader startDownload:3 completion:^(int32_t result, NSError *completionError) {
            received = result;
            failure = completionError;
            dispatch_semaphore_signal(done);
        }];
    });
    [finished cancel];
    CHECK(received == 3 && failure == nil);
}

// create() opens a new C++ downloader each time, and shared() always returns the one shared downloader, whose async operations Objective-C awaits.
static void checkFactories(void) {
    NSError *error = nil;
    DownloadsDownloader *shared = [DownloadsDownloader sharedWithError:&error];
    CHECK(error == nil && shared != nil);

    int32_t opened = 0;
    CHECK([DownloadsDownloader openedWithResult:&opened error:&error]);

    __block int32_t received = 0;
    __block NSError *failure = nil;
    await(^(dispatch_semaphore_t done) {
        [[DownloadsDownloader sharedWithError:nil] download:4 completion:^(int32_t result, NSError *completionError) {
            received = result;
            failure = completionError;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(received == 4 && failure == nil);

    int32_t again = 0;
    CHECK([DownloadsDownloader openedWithResult:&again error:&error] && again == opened);

    DownloadsDownloader *created = [DownloadsDownloader createWithError:&error];
    CHECK(error == nil && created != nil);
    CHECK([DownloadsDownloader openedWithResult:&again error:&error] && again == opened + 1);

    await(^(dispatch_semaphore_t done) {
        [created download:6 completion:^(int32_t result, NSError *completionError) {
            received = result;
            failure = completionError;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(received == 6 && failure == nil);
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        DownloadsDownloader *downloader = [DownloadsDownloader sharedWithError:&error];
        CHECK(error == nil && downloader != nil);
        checkStartedCalls(downloader);
        checkFactories();
        printf("Objective-C cancellation passed\n");
    }

    return EXIT_SUCCESS;
}
