#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// The distance in meters the app already uses, which PolyGlue never generates.
@interface MAPDistance : NSObject

@property(nonatomic, readonly) double meters;

- (instancetype)initWithMeters:(double)meters NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
