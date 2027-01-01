#include <float.h>
#include <math.h>
#import <polyglue/objc/error.h>
#import <polyglue/objc/service-registry.h>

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

static void verifyCppProvider(void) {
    require(set_cpp_calculator_service() == POLYGLUE_OK);
    NSError *error = nil;
    id<CalcCalculator> calculator = [PolyGlueServiceRegistry get:@protocol(CalcCalculator) error:&error];
    require(calculator != nil && error == nil);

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
    require([error.domain isEqualToString:PolyGlueErrorDomain] && error.code == PolyGlueStatusProviderFailed);
    require([PolyGlueServiceRegistry clear:@protocol(CalcCalculator) error:&error]);
}

// The slot keeps the Objective-C provider alive while it is set and releases it when cleared.
static void verifyObjcProvider(void) {
    __weak ObjcCalculator *weakProvider;
    @autoreleasepool {
        ObjcCalculator *provider = [[ObjcCalculator alloc] initWithRegistrationThread:pthread_self()];
        weakProvider = provider;
        NSError *error = nil;
        require([PolyGlueServiceRegistry set:@protocol(CalcCalculator) object:provider error:&error] && error == nil);
    }

    require(weakProvider != nil);
    require(verify_calculator_service() == POLYGLUE_OK);

    @autoreleasepool {
        NSError *error = nil;
        require([PolyGlueServiceRegistry clear:@protocol(CalcCalculator) error:&error]);
    }

    require(weakProvider == nil);
}

// C++ sets a calculator that Objective-C calls, then Objective-C sets one that C++ calls from its own thread.
static void verifyServiceSlot(void) {
    NSError *error = nil;
    id<CalcCalculator> service = [PolyGlueServiceRegistry get:@protocol(CalcCalculator) error:&error];
    require(service != nil && error == nil);
    require(![PolyGlueServiceRegistry contains:@protocol(CalcCalculator) error:&error] && error == nil);

    require(set_cpp_calculator_service() == POLYGLUE_OK);
    require([PolyGlueServiceRegistry contains:@protocol(CalcCalculator) error:&error]);
    CalcAnswer *answer = [service sum:[[CalcOperands alloc] initWithLeftValue:2 rightValue:3] error:&error];
    require(answer.value == 5 && error == nil);

    ObjcCalculator *provider = [[ObjcCalculator alloc] initWithRegistrationThread:pthread_self()];
    require([PolyGlueServiceRegistry set:@protocol(CalcCalculator) object:provider error:&error]);
    require(verify_calculator_service() == POLYGLUE_OK);

    require([PolyGlueServiceRegistry clear:@protocol(CalcCalculator) error:&error]);
    require([service sum:[[CalcOperands alloc] initWithLeftValue:2 rightValue:3] error:&error] == nil && error.code == PolyGlueStatusMissingService);
}

// Closing takes only what Objective-C bound. C++ still holds nothing of it afterwards, and the next implementation connects again.
static void verifyHostClose(void) {
    NSError *error = nil;
    ObjcCalculator *provider = [[ObjcCalculator alloc] initWithRegistrationThread:pthread_self()];
    require([PolyGlueServiceRegistry set:@protocol(CalcCalculator) object:provider error:&error]);
    require([PolyGlueServiceRegistry closeWithTimeoutMilliseconds:5000 error:&error] && error == nil);
    require(![PolyGlueServiceRegistry contains:@protocol(CalcCalculator) error:&error] && error == nil);

    require(set_cpp_calculator_service() == POLYGLUE_OK);
    require([PolyGlueServiceRegistry closeWithTimeoutMilliseconds:5000 error:&error]);
    require([PolyGlueServiceRegistry contains:@protocol(CalcCalculator) error:&error]);

    require([PolyGlueServiceRegistry set:@protocol(CalcCalculator) object:provider error:&error]);
    require(verify_calculator_service() == POLYGLUE_OK);
    require([PolyGlueServiceRegistry clear:@protocol(CalcCalculator) error:&error]);
}

int main(void) {
    @autoreleasepool {
        @autoreleasepool {
            verifyServiceSlot();
        }
        @autoreleasepool {
            verifyCppProvider();
        }
        verifyObjcProvider();
        @autoreleasepool {
            verifyHostClose();
        }
        puts("Objective-C calculator interop passed");
        puts("Objective-C service slots passed");
    }
}
