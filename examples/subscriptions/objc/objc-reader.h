#import "subscriptions-reader.h"

#pragma once

NS_ASSUME_NONNULL_BEGIN

// The reader records every topic C++ publishes to it.
@interface ObjcReader : NSObject <SubscriptionsReader>
@property(nonatomic, readonly, copy) NSArray<NSString *> *topics;
@end

NS_ASSUME_NONNULL_END
