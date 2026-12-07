#import "objc-taster.h"
#import "objc-baker.h"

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

static void checkCompletions(TasksBakery *bakery) {
    TasksOrder *order = [[TasksOrder alloc] initWithName:@"a" size:3];
    __block int32_t count = 0;
    __block NSError *failure = nil;
    await(^(dispatch_semaphore_t done) {
        [bakery count:order completion:^(int32_t result, NSError *error) {
            count = result;
            failure = error;
            CHECK(![NSThread isMainThread]);
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(count == 6 && failure == nil);

    __block TasksOrder *repeated = nil;
    await(^(dispatch_semaphore_t done) {
        [bakery repeat:order completion:^(TasksOrder *result, NSError *error) {
            repeated = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(failure == nil && [repeated.name isEqualToString:@"a!"] && repeated.size == 4);

    await(^(dispatch_semaphore_t done) {
        [bakery resetWithCompletion:^(NSError *error) {
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(failure == nil);

    __block NSString *found = nil;
    await(^(dispatch_semaphore_t done) {
        [bakery find:@"key" completion:^(NSString *result, NSError *error) {
            found = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(failure == nil && [found isEqualToString:@"found key"]);

    await(^(dispatch_semaphore_t done) {
        [bakery find:@"none" completion:^(NSString *result, NSError *error) {
            found = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(failure == nil && found == nil);

    __block TasksReceipt *receipt = nil;
    await(^(dispatch_semaphore_t done) {
        [bakery open:@"h" completion:^(TasksReceipt *result, NSError *error) {
            receipt = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    NSError *error = nil;
    CHECK(failure == nil && [[receipt labelWithError:&error] isEqualToString:@"receipt h"]);

    __block BOOL flagged = YES;
    await(^(dispatch_semaphore_t done) {
        [bakery flag:YES completion:^(BOOL result, NSError *error) {
            flagged = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(failure == nil && !flagged);

    await(^(dispatch_semaphore_t done) {
        [bakery refuseWithCompletion:^(int32_t result, NSError *error) {
            count = result;
            failure = error;
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK(count == 0 && [failure.domain isEqualToString:PolyGlueObjcErrorDomain] && failure.code == PolyGlueStatusInvalidState);
    CHECK([failure.localizedDescription isEqualToString:@"The bakery is closed"]);
}

static void checkCallbacks(TasksBakery *bakery) {
    NSError *error = nil;
    NSMutableArray<NSString *> *reports = [NSMutableArray array];
    int32_t steps = 0;
    CHECK([bakery progress:3 report:^BOOL(int32_t done, int32_t total, NSError **failure) {
        (void)failure;
        [reports addObject:[NSString stringWithFormat:@"%d/%d", done, total]];
        return YES;
    } result:&steps error:&error]);
    CHECK(steps == 3 && [reports isEqualToArray:(@[@"1/3", @"2/3", @"3/3"])]);

    __block int32_t fired = 0;
    CHECK([bakery keep:^BOOL(int32_t done, int32_t total, NSError **failure) {
        (void)failure;
        fired = done * 1000 + total;
        return YES;
    } error:&error]);
    int32_t done = 0;
    CHECK([bakery fire:5 result:&done error:&error] && done == 5 && fired == 5100);

    __block int32_t calls = 0;
    int32_t accepted = 0;
    CHECK([bakery once:^BOOL(int32_t value, int32_t total, NSError **failure) {
        (void)value;
        (void)total;
        (void)failure;
        calls += 1;
        return YES;
    } result:&accepted error:&error]);
    CHECK(accepted == 1 && calls == 1);

    NSString *applied = [bakery apply:^NSString *(NSString *text, NSError **failure) {
        (void)failure;
        return text.uppercaseString;
    } text:@"olá" error:&error];
    CHECK([applied isEqualToString:@"OLÁ|"]);
    error = nil;
    CHECK([bakery apply:^NSString *(NSString *text, NSError **failure) {
        (void)text;
        *failure = [NSError errorWithDomain:PolyGlueObjcErrorDomain code:PolyGlueStatusInvalidState userInfo:nil];
        return nil;
    } text:@"x" error:&error] == nil && error.code == PolyGlueStatusInvalidState);

    ObjcTaster *taster = [[ObjcTaster alloc] init];
    int32_t visited = 0;
    error = nil;
    CHECK([bakery visit:taster result:&visited error:&error] && visited == 60);
    int32_t late = 0;
    CHECK(taster.kept != nil && !taster.kept(1, &late, &error) && error != nil);
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        TasksBakery *bakery = [TasksBakery sharedWithError:&error];
        CHECK(bakery != nil);

        checkCompletions(bakery);
        checkCallbacks(bakery);

        CHECK([TasksBakerService set:[[ObjcBaker alloc] init] error:&error]);
        int32_t served = 0;
        CHECK([bakery serveWithResult:&served error:&error] && served == 7);
        CHECK([TasksBakerService clearWithError:&error] && [TasksBakeryService clearWithError:&error]);
        printf("Objective-C async and callbacks passed\n");
    }

    return 0;
}
