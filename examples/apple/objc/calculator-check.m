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

static void verifyCppProvider(pg_token context) {
    pg_token native = {0};
    require(bind_cpp_calculator(context, &native) == PG_OK);
    NSError *error = nil;
    PGObjcProvider *owner = [PGObjcProvider retainingNativeOwner:native error:&error];
    require(owner != nil && error == nil);
    require(pg_provider_release(native) == PG_OK);

    id<CalcCalculator> calculator = CalcCalculatorConnect(owner, &error);
    require(calculator != nil && error == nil);
    require([owner closeWithError:&error]);
    require(CalcCalculatorConnect(owner, &error) == nil && error.code == PG_STALE_HANDLE);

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
    require([error.domain isEqualToString:PGObjcErrorDomain] && error.code == PG_PROVIDER_FAILED);
}

static void verifyObjcProvider(pg_token context) {
    __weak ObjcCalculator *weakProvider;
    pg_token native = {0};
    @autoreleasepool {
        ObjcCalculator *provider = [[ObjcCalculator alloc] initWithRegistrationThread:pthread_self()];
        weakProvider = provider;
        NSError *error = nil;
        PGObjcProvider *bound = CalcCalculatorBind(provider, context, &error);
        require(bound != nil && error == nil);
        require([bound retainNativeOwner:&native error:&error]);
        require([bound closeWithError:&error]);
    }

    require(weakProvider != nil);
    require(verify_foreign_calculator(native) == PG_OK);
    require(pg_context_close(context) == PG_DRAIN_PENDING);

    __weak ObjcCalculator *weakRejected;
    @autoreleasepool {
        ObjcCalculator *provider = [[ObjcCalculator alloc] initWithRegistrationThread:pthread_self()];
        weakRejected = provider;
        NSError *error = nil;
        require(CalcCalculatorBind(provider, context, &error) == nil);
        require(error.code == PG_CLOSED_CONTEXT);
    }

    require(weakRejected == nil);
    require(pg_provider_release(native) == PG_OK);
    require(weakProvider == nil);
}

int main(void) {
    @autoreleasepool {
        pg_token context = {0};
        require(pg_context_open(&context) == PG_OK);
        @autoreleasepool {
            verifyCppProvider(context);
        }
        verifyObjcProvider(context);
        require(pg_context_close(context) == PG_OK);
        require(pg_context_release(context) == PG_OK);
        puts("Objective-C calculator interop passed");
    }
}
