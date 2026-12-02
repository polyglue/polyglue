#import "objc-watcher.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

// Each completion arrives on a global queue, so the check waits for it with a semaphore.
static void await(void (^start)(dispatch_semaphore_t done)) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    start(done);
    CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
}

// A declared token reaches C++ without cancel authority, and a cancelled token stops both a synchronous and an async call.
static void checkDeclaredTokens(DownloadsDownloader *downloader) {
    NSError *error = nil;
    PolyGlueObjcCancellationSource *source = [[PolyGlueObjcCancellationSource alloc] initWithError:&error];
    CHECK(error == nil && source != nil && !source.token.cancelled);

    int32_t probed = 0;
    CHECK([downloader probe:5 cancellation:source.token result:&probed error:&error] && probed == 5);

    __block int32_t received = 0;
    __block NSError *failure = nil;
    await(^(dispatch_semaphore_t done) {
        [downloader download:7 cancellation:source.token completion:^(int32_t result, NSError *completionError) {
            received = result;
            failure = completionError;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(received == 7 && failure == nil);

    // An empty download stays pending in C++ until the source cancels it.
    await(^(dispatch_semaphore_t done) {
        [downloader download:0 cancellation:source.token completion:^(int32_t result, NSError *completionError) {
            (void)result;
            failure = completionError;
            dispatch_semaphore_signal(done);
        }];
        [source cancel];
    });
    CHECK(failure.code == PolyGlueStatusCancelled && source.token.cancelled);

    CHECK(![downloader probe:5 cancellation:source.token result:&probed error:&error] && error.code == PolyGlueStatusCancelled);
}

// The start companion cancels only its own operation, and the completion still runs exactly once.
static void checkStartCompanion(DownloadsDownloader *downloader) {
    __block NSError *failure = nil;
    __block int count = 0;
    await(^(dispatch_semaphore_t done) {
        PolyGlueObjcAsyncCall *call = [downloader startHoldWithCompletion:^(int32_t result, NSError *error) {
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
    __block PolyGlueObjcAsyncCall *finished = nil;
    await(^(dispatch_semaphore_t done) {
        NSError *error = nil;
        PolyGlueObjcCancellationSource *source = [[PolyGlueObjcCancellationSource alloc] initWithError:&error];
        finished = [downloader startDownload:3 cancellation:source.token completion:^(int32_t result, NSError *completionError) {
            received = result;
            failure = completionError;
            dispatch_semaphore_signal(done);
        }];
    });
    [finished cancel];
    CHECK(received == 3 && failure == nil);
}

// C++ owns the source, the Objective-C watcher observes the token it receives, and an already cancelled token never enters the watcher.
static void checkWatcher(DownloadsDownloader *downloader) {
    NSError *error = nil;
    ObjcWatcher *watcher = [[ObjcWatcher alloc] init];
    BOOL cancelled = YES;
    CHECK([downloader watch:watcher cancelled:NO result:&cancelled error:&error] && !cancelled);
    CHECK(![downloader watch:watcher cancelled:YES result:&cancelled error:&error]);
    CHECK(error.code == PolyGlueStatusCancelled);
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
        PolyGlueObjcCancellationSource *source = [[PolyGlueObjcCancellationSource alloc] initWithError:nil];
        [[DownloadsDownloader sharedWithError:nil] download:4 cancellation:source.token completion:^(int32_t result, NSError *completionError) {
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
        PolyGlueObjcCancellationSource *source = [[PolyGlueObjcCancellationSource alloc] initWithError:nil];
        [created download:6 cancellation:source.token completion:^(int32_t result, NSError *completionError) {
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
        CHECK([DownloadsSetup installWithError:&error]);
        DownloadsDownloader *downloader = [DownloadsDownloaderService getWithError:&error];
        CHECK(error == nil && downloader != nil);
        checkDeclaredTokens(downloader);
        checkStartCompanion(downloader);
        checkWatcher(downloader);
        checkFactories();
        CHECK([DownloadsDownloaderService clearWithError:&error]);
        printf("Objective-C cancellation passed\n");
    }

    return EXIT_SUCCESS;
}
