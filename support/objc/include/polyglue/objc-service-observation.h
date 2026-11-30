#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Receives the change signals of one service until it is closed or released.
NS_SWIFT_NAME(ServiceObservation)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcServiceObservation : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// Stops new signals. A handler already queued may still run once.
- (void)close;
@end

NS_ASSUME_NONNULL_END
