#include <float.h>
#include <math.h>
#import "calculator-answer.h"
#import "calculator-operands.h"

#import "objc-calculator.h"

@implementation ObjcCalculator {
    pthread_t storedRegistrationThread;
}

- (instancetype)initWithRegistrationThread:(pthread_t)thread {
    self = [super init];
    if (self != nil) {
        storedRegistrationThread = thread;
    }

    return self;
}

- (CalcAnswer *)sum:(CalcOperands *)input error:(NSError **)error {
    (void)error;

    if (pthread_equal(storedRegistrationThread, pthread_self()) || input.leftValue < 0) {
        [NSException raise:NSInvalidArgumentException format:@"Invalid calculator call"];
    }

    const BOOL nonnegative = input.rightValue >= 0;
    return [[CalcAnswer alloc] initWithValue:(int64_t)input.leftValue + input.rightValue nonnegativeRight:nonnegative ratio:nonnegative ? -0.0f : INFINITY precision:nonnegative ? DBL_TRUE_MIN : NAN];
}

- (BOOL)resetWithError:(NSError **)error {
    (void)error;
    return pthread_equal(storedRegistrationThread, pthread_self()) ? NO : YES;
}
@end
