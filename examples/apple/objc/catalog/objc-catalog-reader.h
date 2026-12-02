#import "objc-catalog-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C reader that C++ calls through a list of readers.
@interface ObjcCatalogReader : NSObject <CatalogReader>
- (instancetype)initWithWeight:(int32_t)weight;
@end

NS_ASSUME_NONNULL_END
