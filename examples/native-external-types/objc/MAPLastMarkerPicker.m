#import "MAPLastMarkerPicker.h"

#import "MAPMarker.h"

@implementation MAPLastMarkerPicker

- (nullable MAPMarker *)pick:(NSArray<MAPMarker *> *)markers error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return markers.lastObject;
}

- (void)create:(NSString *)title completion:(void (^)(MAPMarker *_Nullable result, NSError *_Nullable error))completion {
    __block int32_t taps = 0;
    completion([[MAPMarker alloc] initWithTitle:title
                                          onTap:^int32_t {
                                              return ++taps;
                                          }],
               nil);
}

@end
