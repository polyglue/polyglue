#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Names an implementation without keeping it alive. `lock` returns it while it lives, or nil after its last owner has gone.
NS_SWIFT_NAME(ObjcWeakRef)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcWeakRef<__covariant ObjectType> : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// Weakens a reference that crosses as a native provider, such as one received from another language. An Objective-C implementation has no native owner to weaken, so it fails with an invalid argument error.
- (nullable instancetype)initWeakening:(ObjectType)value error:(NSError *_Nullable *_Nullable)error NS_SWIFT_NAME(init(weakening:));
/// Whether this reference names no implementation at all.
@property(nonatomic, readonly, getter=isEmpty) BOOL empty;
/// The implementation while it lives, or nil after its last owner has gone. A failure sets the error.
- (nullable ObjectType)lockWithError:(NSError *_Nullable *_Nullable)error __attribute__((swift_error(nonnull_error)));
@end

NS_ASSUME_NONNULL_END
