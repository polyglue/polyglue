#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C dog that C++ receives as an animal and casts back to a dog.
@interface ObjcDog : NSObject <PolyGlueZooDog>
- (instancetype)initWithName:(NSString *)name;
@end

NS_ASSUME_NONNULL_END
