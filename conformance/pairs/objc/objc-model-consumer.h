#import <Foundation/Foundation.h>
#import "objc-recorder.h"
#import "pairs-model-partner.h"

NS_ASSUME_NONNULL_BEGIN

/// Calls every operation of a model partner from Objective-C and records each passed case. The Objective-C partner computes the expected answers.
@interface ObjcModelConsumer : NSObject

- (instancetype)initWithPartner:(id<PairsModelPartner>)partner recorder:(ObjcRecorder *)recorder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

- (void)verify;

@end

NS_ASSUME_NONNULL_END
