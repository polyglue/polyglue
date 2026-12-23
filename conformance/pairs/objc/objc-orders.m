#import "objc-orders.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcOrders

+ (PairsOrder *)plain {
    PairsBuyer *buyer = [[PairsBuyer alloc] initWithName:@"Ana" level:PairsLevelLow];
    PairsInt32Array *counts = [self counts:NSData.data];
    PairsPageBuyer *page = [[PairsPageBuyer alloc] initWithItems:@[] next:0];
    NSArray<NSArray<NSNumber *> *> *rows = @[ @[ @1, @2 ], @[], @[ @3 ] ];
    return [PairsOrder makeWithBuyer:buyer counts:counts names:@[] rows:rows tags:NSSet.set prices:@{} groups:@{@"first" : @[ @1, @2 ], @"none" : @[]} payment:[PairsPayment cash] page:page configure:nil];
}

+ (PairsOrder *)full {
    PairsOrder *order = self.plain;
    NSMutableData *values = [NSMutableData dataWithLength:5000 * sizeof(int32_t)];
    int32_t *items = values.mutableBytes;
    NSMutableArray<NSString *> *names = [NSMutableArray array];

    for (int32_t index = 0; index < 5000; ++index) {
        items[index] = index * -3;
        [names addObject:[NSString stringWithFormat:@"name %d", index]];
    }

    PairsBuyer *nameless = [[PairsBuyer alloc] initWithName:@"" level:PairsLevelHigh];
    PairsPageBuyer *page = [[PairsPageBuyer alloc] initWithItems:@[ order.buyer, nameless ] next:41];
    return [PairsOrder makeWithBuyer:order.buyer counts:[self counts:values] names:names rows:order.rows tags:order.tags prices:order.prices groups:order.groups payment:order.payment page:page configure:nil];
}

+ (PairsOrder *)repeated {
    PairsOrder *order = self.plain;
    NSSet<NSString *> *tags = [NSSet setWithObjects:@"new", @"old", nil];
    NSDictionary<NSString *, NSNumber *> *prices = @{@"" : @1, @"a b" : @-2, @"caf\u00E9" : @3};
    return [PairsOrder makeWithBuyer:order.buyer
                              counts:order.counts
                               names:@[ @"a", @"b", @"a" ]
                                rows:order.rows
                                tags:tags
                              prices:prices
                              groups:order.groups
                             payment:[PairsPayment card:@"paid"]
                                page:order.page
                           configure:^(PairsOrderOptions *options) {
                             options.copies = 3;
                             options.note = @"";
                             options.limit = -PairsLimit;
                           }];
}

+ (PairsInt32Array *)counts:(NSData *)values {
    PairsInt32Array *counts = [[PairsInt32Array alloc] initWithValues:values.bytes count:values.length / sizeof(int32_t) error:NULL];
    NSAssert(counts != nil, @"The counts of an order are valid");
    return counts;
}

@end

NS_ASSUME_NONNULL_END
