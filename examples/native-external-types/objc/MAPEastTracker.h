#import "geo-tracker.h"

NS_ASSUME_NONNULL_BEGIN

// Moves each point it receives east by the given degrees, so a large step leaves the map and its result fails to convert.
@interface MAPEastTracker : NSObject <GeoTracker>

- (instancetype)initWithDegrees:(double)degrees NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
