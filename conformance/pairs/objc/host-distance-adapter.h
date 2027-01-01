#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@class HostDistance;

/// Converts between the distance of the app and its representation for Objective-C, and rejects a negative number in both directions.
@interface HostDistanceAdapter : NSObject

+ (nullable NSNumber *)toRepresentation:(HostDistance *)value error:(NSError *_Nullable *_Nullable)error;
+ (nullable HostDistance *)fromRepresentation:(NSNumber *)value error:(NSError *_Nullable *_Nullable)error;

@end

NS_ASSUME_NONNULL_END
