#import "MAPMarkerHandle.h"

#import "MAPMarker.h"

@implementation MAPMarkerHandle {
    MAPMarker *storedMarker;
}

- (instancetype)initWithMarker:(MAPMarker *)marker {
    self = [super init];

    if (self != nil) {
        storedMarker = marker;
    }

    return self;
}

- (nullable NSString *)titleWithError:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return storedMarker.title;
}

- (BOOL)tapWithResult:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    *result = [storedMarker tap];
    return YES;
}

@end
