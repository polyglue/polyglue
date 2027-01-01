#import <Foundation/Foundation.h>
#import "objc-recorder.h"
#import "pairs-buffer-partner.h"

NS_ASSUME_NONNULL_BEGIN

/// Lends and shares bytes with a partner from Objective-C and records each passed case.
@interface ObjcBufferConsumer : NSObject

- (instancetype)initWithPartner:(id<PairsBufferPartner>)partner recorder:(ObjcRecorder *)recorder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

- (void)verify;

@end

NS_ASSUME_NONNULL_END
