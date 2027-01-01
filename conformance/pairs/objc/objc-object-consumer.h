#import <Foundation/Foundation.h>
#import "objc-recorder.h"
#import "pairs-object-partner.h"

NS_ASSUME_NONNULL_BEGIN

/// Exchanges objects and callbacks with a partner from Objective-C and records each passed case.
@interface ObjcObjectConsumer : NSObject

- (instancetype)initWithPartner:(id<PairsObjectPartner>)partner recorder:(ObjcRecorder *)recorder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

- (void)verify;

@end

NS_ASSUME_NONNULL_END
