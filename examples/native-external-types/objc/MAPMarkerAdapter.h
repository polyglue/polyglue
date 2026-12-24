#import <Foundation/Foundation.h>

@class MAPMarker;
@protocol GeoMarkerHandle;

NS_ASSUME_NONNULL_BEGIN

// Converts between the app's MAPMarker and the interface other languages tap it through, and rejects a marker without a title in both directions. It returns nil with an error for a marker it rejects.
@interface MAPMarkerAdapter : NSObject

+ (nullable id<GeoMarkerHandle>)toRepresentation:(MAPMarker *)value error:(NSError *_Nullable *_Nullable)error;
+ (nullable MAPMarker *)fromRepresentation:(id<GeoMarkerHandle>)value error:(NSError *_Nullable *_Nullable)error;

@end

NS_ASSUME_NONNULL_END
