#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// The map point the app already uses, which PolyGlue never generates.
@interface MAPGeoPoint : NSObject

@property(nonatomic, readonly) double latitude;
@property(nonatomic, readonly) double longitude;

- (instancetype)initWithLatitude:(double)latitude longitude:(double)longitude NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
