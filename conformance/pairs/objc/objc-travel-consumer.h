#import <Foundation/Foundation.h>
#import "objc-recorder.h"
#import "pairs-travel-partner.h"

NS_ASSUME_NONNULL_BEGIN

/// Passes the classes of the app and the types of other modules to a partner from Objective-C and records each passed case.
@interface ObjcTravelConsumer : NSObject

- (instancetype)initWithPartner:(id<PairsTravelPartner>)partner recorder:(ObjcRecorder *)recorder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

- (void)verify;

@end

NS_ASSUME_NONNULL_END
