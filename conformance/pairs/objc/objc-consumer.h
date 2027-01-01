#import <Foundation/Foundation.h>
#import "objc-recorder.h"
#import "pairs-partner.h"

NS_ASSUME_NONNULL_BEGIN

/// Calls every operation of a partner from Objective-C and records each passed case.
@interface ObjcConsumer : NSObject

- (instancetype)initWithPartner:(id<PairsPartner>)partner recorder:(ObjcRecorder *)recorder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

- (void)verify;

@end

NS_ASSUME_NONNULL_END
