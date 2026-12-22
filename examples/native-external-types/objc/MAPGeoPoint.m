#import "MAPGeoPoint.h"

@implementation MAPGeoPoint

- (instancetype)initWithLatitude:(double)latitude longitude:(double)longitude {
    self = [super init];

    if (self != nil) {
        _latitude = latitude;
        _longitude = longitude;
    }

    return self;
}

- (BOOL)isEqual:(id)other {
    if (![other isKindOfClass:[MAPGeoPoint class]]) {
        return NO;
    }

    MAPGeoPoint *point = other;
    return point.latitude == self.latitude && point.longitude == self.longitude;
}

- (NSUInteger)hash {
    return @(self.latitude).hash ^ @(self.longitude).hash;
}

@end
