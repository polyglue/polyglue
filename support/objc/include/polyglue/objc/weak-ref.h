#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Names an object without keeping it alive.
NS_SWIFT_NAME(ObjcWeakRef)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueWeakRef<__covariant ObjectType> : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// Names an object that came from another language. An object of Objective-C fails with an invalid argument, because a weak variable names it already.
- (nullable instancetype)initWithObject:(ObjectType)object error:(NSError **)error NS_SWIFT_NAME(init(_:));
/// The object while it lives, or nil after its last owner has gone. A failure sets the error.
- (nullable ObjectType)lockWithError:(NSError **)error __attribute__((swift_error(nonnull_error)));
@end

NS_ASSUME_NONNULL_END
