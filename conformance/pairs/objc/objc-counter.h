#import "pairs-counter.h"
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// A counter that Objective-C implements.
@interface ObjcCounter : NSObject <PairsCounter>

@property(nonatomic, readonly) int32_t total;

- (instancetype)initWithLabel:(NSString *)label start:(int32_t)start NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
