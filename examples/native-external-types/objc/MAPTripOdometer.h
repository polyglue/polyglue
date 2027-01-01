#import "geo-odometer.h"

NS_ASSUME_NONNULL_BEGIN

// Adds each distance to the meters walked before, so a negative start makes a result that fails to convert.
@interface MAPTripOdometer : NSObject <GeoOdometer>

- (instancetype)initWithMeters:(double)meters NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
