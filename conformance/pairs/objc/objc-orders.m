#import "objc-orders.h"

#import "pairs-buyer-page.h"
#import "pairs-buyer.h"
#import "pairs-constants.h"
#import "pairs-level.h"
#import "pairs-payment.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcOrders

+ (PairsOrder *)plain {
    PairsBuyer *buyer = [[PairsBuyer alloc] initWithName:@"Ana" level:PairsLevelLow];
    PairsBuyerPage *page = [[PairsBuyerPage alloc] initWithItems:@[] next:0];
    NSArray<NSArray<NSNumber *> *> *rows = @[ @[ @1, @2 ], @[], @[ @3 ] ];
    return [[PairsOrder alloc] initWithBuyer:buyer counts:@[] names:@[] rows:rows tags:NSSet.set prices:@{} groups:@{@"first" : @[ @1, @2 ], @"none" : @[]} payment:[PairsPayment cash] page:page];
}

+ (PairsOrder *)full {
    PairsOrder *order = self.plain;
    NSMutableArray<NSNumber *> *counts = [NSMutableArray array];
    NSMutableArray<NSString *> *names = [NSMutableArray array];

    for (int32_t index = 0; index < 5000; ++index) {
        [counts addObject:@(index * -3)];
        [names addObject:[NSString stringWithFormat:@"name %d", index]];
    }

    PairsBuyer *nameless = [[PairsBuyer alloc] initWithName:@"" level:PairsLevelHigh];
    PairsBuyerPage *page = [[PairsBuyerPage alloc] initWithItems:@[ order.buyer, nameless ] next:41];
    return [[PairsOrder alloc] initWithBuyer:order.buyer counts:counts names:names rows:order.rows tags:order.tags prices:order.prices groups:order.groups payment:order.payment page:page];
}

+ (PairsOrder *)repeated {
    PairsOrder *order = self.plain;
    NSSet<NSString *> *tags = [NSSet setWithObjects:@"new", @"old", nil];
    NSDictionary<NSString *, NSNumber *> *prices = @{@"" : @1, @"a b" : @-2, @"caf\u00E9" : @3};
    return [[PairsOrder alloc] initWithBuyer:order.buyer counts:order.counts names:@[ @"a", @"b", @"a" ] rows:order.rows tags:tags prices:prices groups:order.groups payment:[PairsPayment card:@"paid"] page:order.page copies:3 note:@"" limit:-PairsLimit];
}

@end

NS_ASSUME_NONNULL_END
