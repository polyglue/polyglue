#pragma once

#import <polyglue/objc-cancellation-token.h>

NS_ASSUME_NONNULL_BEGIN

/// Owns the right to request cancellation once. Releasing the source does not cancel.
NS_SWIFT_NAME(ObjcCancellationSource)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcCancellationSource : NSObject
/// Returns nil and fills the error when the runtime cannot create a source.
- (nullable instancetype)initWithError:(NSError * _Nullable * _Nullable)error NS_SWIFT_NAME(init());
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// A token for this source that operations observe.
@property (nonatomic, readonly) PolyGlueObjcCancellationToken *token;
/// Requests cancellation. Later requests do nothing.
- (void)cancel;
@end

NS_ASSUME_NONNULL_END
