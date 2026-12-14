#pragma once

#import <polyglue/objc-stream-private.h>

NS_ASSUME_NONNULL_BEGIN

// Feeds a stream that an Objective-C implementation returns into a new native stream, one item at a time, and ends the native stream with the outcome.
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcStreamPump : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
// Creates the native stream and starts reading the Objective-C stream. The source belongs to the caller, and releasing it tells the pump to stop.
+ (polyglue::Status)pump:(PolyGlueObjcStream *)stream offer:(polyglue::ObjcStreamOffer)offer source:(polyglue::abi::Token *)source;
@end

NS_ASSUME_NONNULL_END
