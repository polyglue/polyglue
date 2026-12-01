#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C shelf that C++ calls with a concrete generic instance.
@interface ObjcShelf : NSObject <PolyGluePagesShelf>
@end

NS_ASSUME_NONNULL_END
