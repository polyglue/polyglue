#include <float.h>
#include <math.h>

#import "objc-calculator.h"

@implementation ObjcCalculator {
    pthread_t _registrationThread;
}

- (instancetype)initWithRegistrationThread:(pthread_t)thread {
    self = [super init];
    if (self != nil) {
        _registrationThread = thread;
    }

    return self;
}

- (PGCalculatorAnswer *)sum:(PGCalculatorOperands *)input error:(NSError **)error {
    (void)error;

    if (pthread_equal(_registrationThread, pthread_self()) || input.leftValue < 0) {
        [NSException raise:NSInvalidArgumentException format:@"Invalid calculator call"];
    }

    const BOOL nonnegative = input.rightValue >= 0;
    return [[PGCalculatorAnswer alloc] initWithValue:(int64_t)input.leftValue + input.rightValue nonnegativeRight:nonnegative ratio:nonnegative ? -0.0f : INFINITY precision:nonnegative ? DBL_TRUE_MIN : NAN];
}

- (BOOL)resetWithError:(NSError **)error {
    (void)error;
    return pthread_equal(_registrationThread, pthread_self()) ? NO : YES;
}
@end
