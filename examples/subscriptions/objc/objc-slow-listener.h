#pragma once

#import <Foundation/Foundation.h>
#import "subscriptions-level-listener.h"

NS_ASSUME_NONNULL_BEGIN

// Answers only after a pause, or refuses, and notes whether a level arrived while it was still busy with another.
@interface ObjcSlowListener : NSObject <SubscriptionsLevelListener>
@property(atomic, readonly) NSArray<NSNumber *> *levels;
@property(atomic, readonly) BOOL overlapped;

- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithRefuses:(BOOL)refuses NS_DESIGNATED_INITIALIZER;
@end

NS_ASSUME_NONNULL_END
