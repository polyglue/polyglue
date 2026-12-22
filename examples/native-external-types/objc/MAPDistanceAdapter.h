#import <Foundation/Foundation.h>

@class MAPDistance;

NS_ASSUME_NONNULL_BEGIN

// Converts between the app's MAPDistance and the meters that cross languages, which an NSNumber holds, and rejects a negative distance in both directions by returning nil with an error.
@interface MAPDistanceAdapter : NSObject

+ (nullable NSNumber *)toRepresentation:(MAPDistance *)value error:(NSError *_Nullable *_Nullable)error;
+ (nullable MAPDistance *)fromRepresentation:(NSNumber *)value error:(NSError *_Nullable *_Nullable)error;

@end

NS_ASSUME_NONNULL_END
