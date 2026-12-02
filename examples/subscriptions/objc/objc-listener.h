#pragma once

#import "subscriptions-objc.h"

NS_ASSUME_NONNULL_BEGIN

// The listener records every topic C++ publishes to it.
@interface ObjcListener : NSObject <SubscriptionsListener>
@property(nonatomic, readonly, copy) NSArray<NSString *> *topics;
@end

NS_ASSUME_NONNULL_END
