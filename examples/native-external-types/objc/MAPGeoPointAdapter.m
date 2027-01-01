#import "MAPGeoPointAdapter.h"

#import "MAPGeoPoint.h"
#import "geo-geo-point-value.h"

#include <math.h>

@implementation MAPGeoPointAdapter

+ (BOOL)validLatitude:(double)latitude longitude:(double)longitude error:(NSError *_Nullable *_Nullable)error {
    if (isfinite(latitude) && latitude >= -90.0 && latitude <= 90.0 && isfinite(longitude) && longitude >= -180.0 && longitude <= 180.0) {
        return YES;
    }

    if (error != NULL) {
        *error = [NSError errorWithDomain:@"MAPGeoPoint" code:1 userInfo:@{NSLocalizedDescriptionKey : @"The point is outside the map"}];
    }

    return NO;
}

+ (nullable GeoGeoPointValue *)toRepresentation:(MAPGeoPoint *)value error:(NSError *_Nullable *_Nullable)error {
    if (![self validLatitude:value.latitude longitude:value.longitude error:error]) {
        return nil;
    }

    return [[GeoGeoPointValue alloc] initWithLatitude:value.latitude longitude:value.longitude];
}

+ (nullable MAPGeoPoint *)fromRepresentation:(GeoGeoPointValue *)value error:(NSError *_Nullable *_Nullable)error {
    if (![self validLatitude:value.latitude longitude:value.longitude error:error]) {
        return nil;
    }

    return [[MAPGeoPoint alloc] initWithLatitude:value.latitude longitude:value.longitude];
}

@end
