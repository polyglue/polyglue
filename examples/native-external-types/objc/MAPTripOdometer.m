#import "MAPTripOdometer.h"

#import "MAPDistance.h"

@implementation MAPTripOdometer {
    double storedMeters;
}

- (instancetype)initWithMeters:(double)meters {
    self = [super init];

    if (self != nil) {
        storedMeters = meters;
    }

    return self;
}

- (nullable MAPDistance *)add:(MAPDistance *)walked error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    storedMeters += walked.meters;
    return [[MAPDistance alloc] initWithMeters:storedMeters];
}

@end
