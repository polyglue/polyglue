#import "pairs-stamp-partner.h"
#import <Foundation/Foundation.h>
#import "objc-recorder.h"

NS_ASSUME_NONNULL_BEGIN

/// Calls every operation of a stamp partner from Objective-C and records each passed case.
@interface ObjcStampConsumer : NSObject

- (instancetype)initWithPartner:(id<PairsStampPartner>)partner recorder:(ObjcRecorder *)recorder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

- (void)verify;

@end

NS_ASSUME_NONNULL_END
