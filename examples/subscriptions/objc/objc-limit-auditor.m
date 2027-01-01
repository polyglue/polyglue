#import "objc-limit-auditor.h"

#import "subscriptions-level-check.h"
#import "subscriptions-level-exchange.h"

@implementation ObjcLimitAuditor

- (void)audit:(SubscriptionsLevelCheck)check completion:(void (^)(BOOL result, NSError *_Nullable error))completion {
    check(1, ^(BOOL first, NSError *_Nullable failure) {
      if (failure != nil) {
          completion(NO, failure);
          return;
      }

      check(2, ^(BOOL second, NSError *_Nullable error) {
        completion(first && !second, error);
      });
    });
}

@end
