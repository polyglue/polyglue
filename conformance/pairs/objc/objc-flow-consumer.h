#import <Foundation/Foundation.h>
#import "objc-recorder.h"
#import "pairs-flow-partner.h"

NS_ASSUME_NONNULL_BEGIN

/// Awaits the operations and reads the streams of a partner from Objective-C and records each passed case.
@interface ObjcFlowConsumer : NSObject

- (instancetype)initWithPartner:(id<PairsFlowPartner>)partner recorder:(ObjcRecorder *)recorder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

- (void)verify;

@end

NS_ASSUME_NONNULL_END
