#import "host-distance.h"

NS_ASSUME_NONNULL_BEGIN

@implementation HostDistance

- (instancetype)initWithMeters:(double)meters {
    self = [super init];

    if (self != nil) {
        _meters = meters;
    }

    return self;
}

- (BOOL)isEqual:(nullable id)other {
    return [other isKindOfClass:HostDistance.class] && self.meters == [other meters];
}

- (NSUInteger)hash {
    return @(self.meters).hash;
}

@end

NS_ASSUME_NONNULL_END
