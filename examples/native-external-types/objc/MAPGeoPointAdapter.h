#import <Foundation/Foundation.h>
#import "geo-geo-point-value.h"

@class GeoGeoPointValue;
@class MAPGeoPoint;

NS_ASSUME_NONNULL_BEGIN

// Converts between the app's MAPGeoPoint and the GeoGeoPointValue that crosses languages, and rejects a point outside the map in both directions by returning nil with an error.
@interface MAPGeoPointAdapter : NSObject

+ (nullable GeoGeoPointValue *)toRepresentation:(MAPGeoPoint *)value error:(NSError *_Nullable *_Nullable)error;
+ (nullable MAPGeoPoint *)fromRepresentation:(GeoGeoPointValue *)value error:(NSError *_Nullable *_Nullable)error;

@end

NS_ASSUME_NONNULL_END
