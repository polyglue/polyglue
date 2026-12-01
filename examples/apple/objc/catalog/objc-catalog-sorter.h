#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// Sorts books by the shelf order C++ passes, so a list of records and a list of enums reach Objective-C and a list of records returns.
@interface ObjcCatalogSorter : NSObject <PolyGlueCatalogSorter>
@end

NS_ASSUME_NONNULL_END
