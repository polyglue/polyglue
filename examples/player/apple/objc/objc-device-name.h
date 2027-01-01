#import "player-device-name.h"

#pragma once

NS_ASSUME_NONNULL_BEGIN

/// Names the device the app runs on. The IDL names this class, so the first call from any language creates it and the app never sets it.
@interface ObjcDeviceName : NSObject <PKDeviceName>
/// How many device names the app created, so the check can prove there is one.
@property (class, readonly) NSInteger created;
@end

NS_ASSUME_NONNULL_END
