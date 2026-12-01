#import "objc-echo.h"

@implementation ObjcEcho

- (PolyGlueSubscriptionsSubscription *)bounce:(PolyGlueSubscriptionsSubscription *)subscription error:(NSError **)error {
    if (![subscription.listener heard:@"bounced" error:error]) {
        return nil;
    }

    return subscription;
}

@end
