#import "objc-ledger-auditor.h"

#import "ledger-tier.h"

@implementation ObjcLedgerAuditor

// Sums the totals and counts the tiers, so C++ sees both containers arrive intact.
- (BOOL)review:(NSDictionary<NSString *, NSNumber *> *)totals tiers:(NSSet<NSNumber *> *)tiers result:(int64_t *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    int64_t sum = 0;

    for (NSString *name in totals) {
        sum += totals[name].longLongValue;
    }

    BOOL complete = [tiers containsObject:@(LedgerTierBasic)] && [tiers containsObject:@(LedgerTierGold)];
    *result = sum * 10 + (complete ? (int64_t)tiers.count : 0);
    return YES;
}

@end
