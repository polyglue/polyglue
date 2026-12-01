#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// A started async operation. Cancelling it affects only this operation, and its completion still runs exactly once.
NS_SWIFT_NAME(ObjcAsyncCall)
NS_SWIFT_SENDABLE
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcAsyncCall : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// Requests cancellation of the operation. It does nothing once the operation has finished.
- (void)cancel;
@end

NS_ASSUME_NONNULL_END
