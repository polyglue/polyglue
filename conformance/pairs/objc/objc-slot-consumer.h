#import "pairs-clerk.h"
#import "pairs-slot-partner.h"
#import <Foundation/Foundation.h>
#import "objc-recorder.h"

NS_ASSUME_NONNULL_BEGIN

/// Reaches the clerk of a partner through its slot from Objective-C and records each passed case.
@interface ObjcSlotConsumer : NSObject

- (instancetype)initWithPartner:(id<PairsSlotPartner>)partner recorder:(ObjcRecorder *)recorder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

- (void)verify;

/// Reports whether the slot is empty and a call through the clerk fails because of it.
+ (BOOL)isEmpty:(nullable id<PairsClerk>)clerk;

@end

NS_ASSUME_NONNULL_END
