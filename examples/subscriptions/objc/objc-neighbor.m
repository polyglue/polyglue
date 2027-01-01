#import "objc-neighbor.h"

#import "subscriptions-reader.h"

#import "subscriptions-subscription.h"

@implementation ObjcNeighbor

- (SubscriptionsSubscription *)borrow:(SubscriptionsSubscription *)subscription error:(NSError **)error {
    if (![subscription.reader read:@"borrowed" error:error]) {
        return nil;
    }

    return subscription;
}

@end
