#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Owns one stream and reads it once, one item at a time, so the producer never runs ahead of the reader by more than one item. A stream comes from another language, or from an Objective-C producer block.
NS_SWIFT_NAME(ObjcStream)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcStream<__covariant ObjectType> : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// Creates a stream that Objective-C produces, for an implementation to return. Each time the reader asks for an item, the producer runs once with a deliver block. Call deliver once, from any thread: with the next item, with nil and no error to end the stream, or with an error to fail it. Use NSNull for an absent optional item. After the reader cancels, the producer is not called again and a late delivery is ignored.
+ (instancetype)streamWithProducer:(void (^)(void (^deliver)(ObjectType _Nullable_result item, NSError *_Nullable error)))producer;
/// Asks for the next item and calls the completion once on a global queue: with the item, with nil and no error when the stream ended, or with an error when it failed or was cancelled. An absent optional item is NSNull. Ask again only after the completion ran.
- (void)nextWithCompletion:(void (^)(ObjectType _Nullable_result item, NSError *_Nullable error))completion;
/// Stops reading and tells the producer to stop. A waiting completion and every later read receive a cancelled error. Cancelling a stream that already ended does nothing.
- (void)cancel;
@end

NS_ASSUME_NONNULL_END
