#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// Returns business results to C++, and fails with a runtime error for the title Broken.
@interface ObjcCatalogLender : NSObject <PolyGlueCatalogLender>
@end

NS_ASSUME_NONNULL_END
