#import "objc-echo.h"

@implementation ObjcEcho

- (SubscriptionsSubscription *)bounce:(SubscriptionsSubscription *)subscription error:(NSError **)error {
    if (![subscription.listener heard:@"bounced" error:error]) {
        return nil;
    }

    return subscription;
}

@end
