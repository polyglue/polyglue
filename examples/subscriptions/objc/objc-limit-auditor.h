#import <Foundation/Foundation.h>
#import "subscriptions-level-auditor.h"

NS_ASSUME_NONNULL_BEGIN

// Finds a check right when it accepts the first level and refuses the second.
@interface ObjcLimitAuditor : NSObject <SubscriptionsLevelAuditor>
@end

NS_ASSUME_NONNULL_END
