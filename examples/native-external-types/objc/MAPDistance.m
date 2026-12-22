#import "MAPDistance.h"

@implementation MAPDistance

- (instancetype)initWithMeters:(double)meters {
    self = [super init];

    if (self != nil) {
        _meters = meters;
    }

    return self;
}

- (BOOL)isEqual:(id)other {
    return [other isKindOfClass:[MAPDistance class]] && ((MAPDistance *)other).meters == self.meters;
}

- (NSUInteger)hash {
    return @(self.meters).hash;
}

@end
