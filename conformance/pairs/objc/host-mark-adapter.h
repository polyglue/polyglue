#import <Foundation/Foundation.h>
#import "pairs-mark-value.h"

NS_ASSUME_NONNULL_BEGIN

@class HostMark;
@class PairsMarkValue;

/// Converts between the mark of the app and its representation for Objective-C, and rejects a negative number in both directions.
@interface HostMarkAdapter : NSObject

+ (nullable PairsMarkValue *)toRepresentation:(HostMark *)value error:(NSError *_Nullable *_Nullable)error;
+ (nullable HostMark *)fromRepresentation:(PairsMarkValue *)value error:(NSError *_Nullable *_Nullable)error;

@end

NS_ASSUME_NONNULL_END
