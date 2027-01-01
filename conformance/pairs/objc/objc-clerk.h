#import "pairs-clerk.h"
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// The clerk that Objective-C implements.
@interface ObjcClerk : NSObject <PairsClerk>

- (instancetype)initWithNumber:(int32_t)number NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
