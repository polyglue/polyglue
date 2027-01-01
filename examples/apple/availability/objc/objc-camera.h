#import "optics-camera.h"

#pragma once

NS_ASSUME_NONNULL_BEGIN

// Counts every call that reaches Objective-C, so the check can prove the unavailable method never ran.
@interface ObjcCamera : NSObject <OpticsCamera>

@property(nonatomic, readonly) NSInteger captured;

@end

NS_ASSUME_NONNULL_END
