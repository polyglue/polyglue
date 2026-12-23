#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Lets one waiting call go for every opening, which can also come first.
@interface ObjcGate : NSObject

- (void)open;

/// Runs the work after one opening.
- (void)wait:(dispatch_block_t)work;

@end

NS_ASSUME_NONNULL_END
