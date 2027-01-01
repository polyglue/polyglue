#import <Foundation/Foundation.h>
#import "pairs-named-counter.h"

NS_ASSUME_NONNULL_BEGIN

/// A counter with an owner that Objective-C implements.
@interface ObjcNamedCounter : NSObject <PairsNamedCounter>

- (instancetype)initWithLabel:(NSString *)label owner:(NSString *)owner NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
