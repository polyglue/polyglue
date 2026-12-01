#include <float.h>
#include <math.h>

@import AppCalculator;

#include <stdio.h>
#include <stdlib.h>
#include "calculator-interop.h"
#import "objc-calculator.h"

static void require(BOOL condition) {
    if (!condition) {
        abort();
    }
}

static void verifyCppProvider(polyglue_token context) {
    polyglue_token native = {0};
    require(bind_cpp_calculator(context, &native) == POLYGLUE_OK);
    NSError *error = nil;
    PolyGlueObjcProvider *owner = [PolyGlueObjcProvider retainingNativeOwner:native error:&error];
    require(owner != nil && error == nil);
    require(polyglue_provider_release(native) == POLYGLUE_OK);

    id<CalcCalculator> calculator = CalcCalculatorConnect(owner, &error);
    require(calculator != nil && error == nil);
    require([owner closeWithError:&error]);
    require(CalcCalculatorConnect(owner, &error) == nil && error.code == PolyGlueStatusStaleHandle);

    CalcOperands *operands = [[CalcOperands alloc] initWithLeftValue:INT32_MAX rightValue:23];

    @try {
        [operands setValue:@0 forKey:@"leftValue"];
        abort();
    } @catch (NSException *exception) {
        require([exception.name isEqualToString:NSUndefinedKeyException]);
    }

    CalcAnswer *answer = [calculator sum:operands error:&error];
    CalcAnswer *expected = [[CalcAnswer alloc] initWithValue:INT64_C(2147483670) nonnegativeRight:YES ratio:-0.0f precision:DBL_TRUE_MIN];
    require([answer isEqual:expected] && answer.hash == expected.hash && error == nil);
    CalcAnswer *positiveZero = [[CalcAnswer alloc] initWithValue:INT64_C(2147483670) nonnegativeRight:YES ratio:0.0f precision:DBL_TRUE_MIN];
    require(![answer isEqual:positiveZero]);
    CalcAnswer *firstNaN = [[CalcAnswer alloc] initWithValue:1 nonnegativeRight:NO ratio:INFINITY precision:nan("1")];
    CalcAnswer *secondNaN = [[CalcAnswer alloc] initWithValue:1 nonnegativeRight:NO ratio:INFINITY precision:nan("2")];
    require([firstNaN isEqual:secondNaN] && firstNaN.hash == secondNaN.hash);
    require([calculator resetWithError:&error]);

    CalcOperands *invalid = [[CalcOperands alloc] initWithLeftValue:-1 rightValue:0];
    require([calculator sum:invalid error:&error] == nil);
    require([error.domain isEqualToString:PolyGlueObjcErrorDomain] && error.code == PolyGlueStatusProviderFailed);
}

static void verifyObjcProvider(polyglue_token context) {
    __weak ObjcCalculator *weakProvider;
    polyglue_token native = {0};
    @autoreleasepool {
        ObjcCalculator *provider = [[ObjcCalculator alloc] initWithRegistrationThread:pthread_self()];
        weakProvider = provider;
        NSError *error = nil;
        PolyGlueObjcProvider *bound = CalcCalculatorBind(provider, context, &error);
        require(bound != nil && error == nil);
        require([bound retainNativeOwner:&native error:&error]);
        require([bound closeWithError:&error]);
    }

    require(weakProvider != nil);
    require(verify_foreign_calculator(native) == POLYGLUE_OK);
    require(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);

    __weak ObjcCalculator *weakRejected;
    @autoreleasepool {
        ObjcCalculator *provider = [[ObjcCalculator alloc] initWithRegistrationThread:pthread_self()];
        weakRejected = provider;
        NSError *error = nil;
        require(CalcCalculatorBind(provider, context, &error) == nil);
        require(error.code == PolyGlueStatusClosedContext);
    }

    require(weakRejected == nil);
    require(polyglue_provider_release(native) == POLYGLUE_OK);
    require(weakProvider == nil);
}

static void awaitSignal(dispatch_semaphore_t changed) {
    require(dispatch_semaphore_wait(changed, dispatch_time(DISPATCH_TIME_NOW, 5 * (int64_t)NSEC_PER_SEC)) == 0);
}

// C++ sets a calculator that Objective-C calls, then Objective-C sets one that C++ calls from its own thread.
static void verifyServiceSlot(void) {
    NSError *error = nil;
    id<CalcCalculator> service = [CalcCalculatorService getWithError:&error];
    require(service != nil && error == nil);
    require(![CalcCalculatorService containsWithError:&error] && error == nil);

    dispatch_semaphore_t changed = dispatch_semaphore_create(0);
    dispatch_queue_t queue = dispatch_queue_create("polyglue.calculator.service", DISPATCH_QUEUE_SERIAL);
    PolyGlueObjcServiceObservation *observation = [CalcCalculatorService observeOnQueue:queue handler:^{ dispatch_semaphore_signal(changed); } error:&error];
    require(observation != nil && error == nil);

    require(set_cpp_calculator_service() == POLYGLUE_OK);
    awaitSignal(changed);
    require([CalcCalculatorService containsWithError:&error]);
    CalcAnswer *answer = [service sum:[[CalcOperands alloc] initWithLeftValue:2 rightValue:3] error:&error];
    require(answer.value == 5 && error == nil);

    ObjcCalculator *provider = [[ObjcCalculator alloc] initWithRegistrationThread:pthread_self()];
    require([CalcCalculatorService set:provider error:&error]);
    awaitSignal(changed);
    require(verify_calculator_service() == POLYGLUE_OK);

    require([CalcCalculatorService notifyWithError:&error]);
    awaitSignal(changed);

    require([CalcCalculatorService clearWithError:&error]);
    awaitSignal(changed);
    require([service sum:[[CalcOperands alloc] initWithLeftValue:2 rightValue:3] error:&error] == nil && error.code == PolyGlueStatusMissingService);
    [observation close];
}

int main(void) {
    @autoreleasepool {
        @autoreleasepool {
            verifyServiceSlot();
        }
        polyglue_token context = {0};
        require(polyglue_context_open(&context) == POLYGLUE_OK);
        @autoreleasepool {
            verifyCppProvider(context);
        }
        verifyObjcProvider(context);
        require(polyglue_context_close(context) == POLYGLUE_OK);
        require(polyglue_context_release(context) == POLYGLUE_OK);
        puts("Objective-C calculator interop passed");
        puts("Objective-C service slots passed");
    }
}
