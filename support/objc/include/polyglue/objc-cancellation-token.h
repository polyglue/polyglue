#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Observes the cooperative cancellation of a source without the authority to cancel it.
NS_SWIFT_NAME(ObjcCancellationToken)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcCancellationToken : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// Whether the source requested cancellation. A token that can no longer be read reports cancellation too.
@property (nonatomic, readonly, getter=isCancelled) BOOL cancelled;
@end

NS_ASSUME_NONNULL_END
