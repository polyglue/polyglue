#import "geo-marker-handle.h"

@class MAPMarker;

NS_ASSUME_NONNULL_BEGIN

// Lets other languages reach a marker of the app.
@interface MAPMarkerHandle : NSObject <GeoMarkerHandle>

- (instancetype)initWithMarker:(MAPMarker *)marker NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
