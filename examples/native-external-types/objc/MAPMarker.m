#import "MAPMarker.h"

@implementation MAPMarker {
    int32_t (^storedOnTap)(void);
}

- (instancetype)initWithTitle:(NSString *)title onTap:(int32_t (^)(void))onTap {
    self = [super init];

    if (self != nil) {
        _title = [title copy];
        storedOnTap = [onTap copy];
    }

    return self;
}

- (int32_t)tap {
    return storedOnTap();
}

@end
