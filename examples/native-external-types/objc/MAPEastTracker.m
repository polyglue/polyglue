#import "MAPEastTracker.h"

#import "MAPGeoPoint.h"

@implementation MAPEastTracker {
    double storedDegrees;
}

- (instancetype)initWithDegrees:(double)degrees {
    self = [super init];

    if (self != nil) {
        storedDegrees = degrees;
    }

    return self;
}

- (nullable MAPGeoPoint *)report:(MAPGeoPoint *)point error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return [[MAPGeoPoint alloc] initWithLatitude:point.latitude longitude:point.longitude + storedDegrees];
}

@end
