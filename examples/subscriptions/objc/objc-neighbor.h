#import "subscriptions-neighbor.h"

#pragma once

NS_ASSUME_NONNULL_BEGIN

// The neighbor reads the subscription it borrows from C++ and gives it back unchanged.
@interface ObjcNeighbor : NSObject <SubscriptionsNeighbor>
@end

NS_ASSUME_NONNULL_END
