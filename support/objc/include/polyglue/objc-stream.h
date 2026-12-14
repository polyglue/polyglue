#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Owns one stream from another language and reads it once, one item at a time, so the producer never runs ahead of the reader by more than one item.
NS_SWIFT_NAME(ObjcStream)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcStream<__covariant ObjectType> : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// Asks for the next item and calls the completion once on a global queue: with the item, with nil and no error when the stream ended, or with an error when it failed or was cancelled. An absent optional item is NSNull. Ask again only after the completion ran.
- (void)nextWithCompletion:(void (^)(ObjectType _Nullable_result item, NSError *_Nullable error))completion;
/// Stops reading and tells the producer to stop. A waiting completion and every later read receive a cancelled error. Cancelling a stream that already ended does nothing.
- (void)cancel;
@end

NS_ASSUME_NONNULL_END
