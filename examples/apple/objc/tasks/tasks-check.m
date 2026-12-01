#import "objc-visitor.h"
#import "objc-worker.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

// Each completion arrives on a global queue, so the check waits for it with a semaphore.
static void await(void (^start)(dispatch_semaphore_t done)) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    start(done);
    CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
}

static void checkCompletions(PolyGlueTasksTasks *tasks) {
    PolyGlueTasksJob *job = [[PolyGlueTasksJob alloc] initWithName:@"a" size:3];
    __block int32_t count = 0;
    __block NSError *failure = nil;
    await(^(dispatch_semaphore_t done) {
        [tasks count:job completion:^(int32_t result, NSError *error) {
            count = result;
            failure = error;
            CHECK(![NSThread isMainThread]);
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(count == 6 && failure == nil);

    __block PolyGlueTasksJob *echoed = nil;
    await(^(dispatch_semaphore_t done) {
        [tasks echo:job completion:^(PolyGlueTasksJob *result, NSError *error) {
            echoed = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(failure == nil && [echoed.name isEqualToString:@"a!"] && echoed.size == 4);

    await(^(dispatch_semaphore_t done) {
        [tasks resetWithCompletion:^(NSError *error) {
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(failure == nil);

    __block NSString *found = nil;
    await(^(dispatch_semaphore_t done) {
        [tasks find:@"key" completion:^(NSString *result, NSError *error) {
            found = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(failure == nil && [found isEqualToString:@"found key"]);

    await(^(dispatch_semaphore_t done) {
        [tasks find:@"none" completion:^(NSString *result, NSError *error) {
            found = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(failure == nil && found == nil);

    __block PolyGlueTasksHandle *handle = nil;
    await(^(dispatch_semaphore_t done) {
        [tasks open:@"h" completion:^(PolyGlueTasksHandle *result, NSError *error) {
            handle = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    NSError *error = nil;
    CHECK(failure == nil && [[handle labelWithError:&error] isEqualToString:@"handle h"]);

    __block BOOL flagged = YES;
    await(^(dispatch_semaphore_t done) {
        [tasks flag:YES completion:^(BOOL result, NSError *error) {
            flagged = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(failure == nil && !flagged);

    await(^(dispatch_semaphore_t done) {
        [tasks refuseWithCompletion:^(int32_t result, NSError *error) {
            count = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(count == 0 && [failure.domain isEqualToString:PolyGlueObjcErrorDomain] && failure.code == PolyGlueStatusInvalidState);
}

static void checkCallbacks(PolyGlueTasksTasks *tasks) {
    NSError *error = nil;
    NSMutableArray<NSString *> *reports = [NSMutableArray array];
    int32_t steps = 0;
    CHECK([tasks progress:3 report:^BOOL(int32_t done, int32_t total, NSError **failure) {
        (void)failure;
        [reports addObject:[NSString stringWithFormat:@"%d/%d", done, total]];
        return YES;
    } result:&steps error:&error]);
    CHECK(steps == 3 && [reports isEqualToArray:(@[@"1/3", @"2/3", @"3/3"])]);

    __block int32_t fired = 0;
    CHECK([tasks keep:^BOOL(int32_t done, int32_t total, NSError **failure) {
        (void)failure;
        fired = done * 1000 + total;
        return YES;
    } error:&error]);
    int32_t done = 0;
    CHECK([tasks fire:5 result:&done error:&error] && done == 5 && fired == 5100);

    __block int32_t calls = 0;
    int32_t accepted = 0;
    CHECK([tasks once:^BOOL(int32_t value, int32_t total, NSError **failure) {
        (void)value;
        (void)total;
        (void)failure;
        calls += 1;
        return YES;
    } result:&accepted error:&error]);
    CHECK(accepted == 1 && calls == 1);

    NSString *applied = [tasks apply:^NSString *(NSString *text, NSError **failure) {
        (void)failure;
        return text.uppercaseString;
    } text:@"olá" error:&error];
    CHECK([applied isEqualToString:@"OLÁ|"]);
    error = nil;
    CHECK([tasks apply:^NSString *(NSString *text, NSError **failure) {
        (void)text;
        *failure = [NSError errorWithDomain:PolyGlueObjcErrorDomain code:PolyGlueStatusInvalidState userInfo:nil];
        return nil;
    } text:@"x" error:&error] == nil && error.code == PolyGlueStatusInvalidState);

    ObjcVisitor *visitor = [[ObjcVisitor alloc] init];
    int32_t visited = 0;
    error = nil;
    CHECK([tasks visit:visitor result:&visited error:&error] && visited == 60);
    int32_t late = 0;
    CHECK(visitor.kept != nil && !visitor.kept(1, &late, &error) && error != nil);
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        CHECK([PolyGlueTasksSetup installWithError:&error]);
        PolyGlueTasksTasks *tasks = [PolyGlueTasksTasksService getWithError:&error];
        CHECK(tasks != nil);

        checkCompletions(tasks);
        checkCallbacks(tasks);

        CHECK([PolyGlueTasksWorkerService set:[[ObjcWorker alloc] init] error:&error]);
        int32_t driven = 0;
        CHECK([tasks driveWithResult:&driven error:&error] && driven == 7);
        CHECK([PolyGlueTasksWorkerService clearWithError:&error] && [PolyGlueTasksTasksService clearWithError:&error]);
        printf("Objective-C async and callbacks passed\n");
    }

    return 0;
}
