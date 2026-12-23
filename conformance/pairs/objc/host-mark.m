#import "host-mark.h"

NS_ASSUME_NONNULL_BEGIN

@implementation HostMark

- (instancetype)initWithLabel:(NSString *)label weight:(double)weight {
    self = [super init];

    if (self != nil) {
        _label = [label copy];
        _weight = weight;
    }

    return self;
}

- (BOOL)isEqual:(nullable id)other {
    return [other isKindOfClass:HostMark.class] && [self.label isEqualToString:[other label]] && self.weight == [other weight];
}

- (NSUInteger)hash {
    return @(self.weight).hash;
}

@end

NS_ASSUME_NONNULL_END
