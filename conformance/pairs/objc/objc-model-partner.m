#import "objc-model-partner.h"

#import <polyglue/objc/result.h>
#import "pairs-buyer-page.h"
#import "pairs-buyer.h"
#import "pairs-constants.h"
#import "pairs-level.h"
#import "pairs-order.h"
#import "pairs-payment.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcModelPartner

- (nullable NSArray<NSNumber *> *)nextCounts:(NSArray<NSNumber *> *)value error:(NSError *_Nullable *_Nullable)error {
    return [value.reverseObjectEnumerator.allObjects arrayByAddingObject:@9];
}

- (nullable NSArray<NSString *> *)nextNames:(NSArray<NSString *> *)value error:(NSError *_Nullable *_Nullable)error {
    return [value.reverseObjectEnumerator.allObjects arrayByAddingObject:@"end"];
}

- (nullable NSArray<NSArray<NSNumber *> *> *)nextRows:(NSArray<NSArray<NSNumber *> *> *)value error:(NSError *_Nullable *_Nullable)error {
    return [value.reverseObjectEnumerator.allObjects arrayByAddingObject:@[ @9 ]];
}

- (nullable NSSet<NSString *> *)nextTags:(NSSet<NSString *> *)value error:(NSError *_Nullable *_Nullable)error {
    return [value setByAddingObject:@"new"];
}

- (nullable NSDictionary<NSString *, NSNumber *> *)nextPrices:(NSDictionary<NSString *, NSNumber *> *)value error:(NSError *_Nullable *_Nullable)error {
    NSMutableDictionary<NSString *, NSNumber *> *prices = [NSMutableDictionary dictionary];

    for (NSString *name in value) {
        prices[name] = @(value[name].intValue + 1);
    }

    return prices;
}

- (nullable NSDictionary<NSString *, NSArray<NSNumber *> *> *)nextGroups:(NSDictionary<NSString *, NSArray<NSNumber *> *> *)value error:(NSError *_Nullable *_Nullable)error {
    NSMutableDictionary<NSString *, NSArray<NSNumber *> *> *groups = [NSMutableDictionary dictionary];

    for (NSString *name in value) {
        groups[name] = [value[name].reverseObjectEnumerator.allObjects arrayByAddingObject:@9];
    }

    return groups;
}

- (nullable PairsPayment *)nextPayment:(PairsPayment *)value error:(NSError *_Nullable *_Nullable)error {
    if (value.tag == PairsPaymentTagCash) {
        return [PairsPayment card:@"paid"];
    }

    return [value.card isEqualToString:@"paid"] ? [PairsPayment cash] : value;
}

- (nullable PairsBuyerPage *)nextPage:(PairsBuyerPage *)value error:(NSError *_Nullable *_Nullable)error {
    PairsBuyer *last = [[PairsBuyer alloc] initWithName:@"last" level:PairsLevelHigh];
    return [[PairsBuyerPage alloc] initWithItems:[value.items arrayByAddingObject:last] next:value.next + 1];
}

- (nullable PairsOrder *)nextOrder:(PairsOrder *)value error:(NSError *_Nullable *_Nullable)error {
    NSArray<NSNumber *> *counts = [self nextCounts:value.counts error:error];
    NSArray<NSString *> *names = [self nextNames:value.names error:error];
    NSArray<NSArray<NSNumber *> *> *rows = [self nextRows:value.rows error:error];
    NSSet<NSString *> *tags = [self nextTags:value.tags error:error];
    NSDictionary<NSString *, NSNumber *> *prices = [self nextPrices:value.prices error:error];
    NSDictionary<NSString *, NSArray<NSNumber *> *> *groups = [self nextGroups:value.groups error:error];
    PairsPayment *payment = [self nextPayment:value.payment error:error];
    PairsBuyerPage *page = [self nextPage:value.page error:error];
    return [[PairsOrder alloc] initWithBuyer:value.buyer counts:counts names:names rows:rows tags:tags prices:prices groups:groups payment:payment page:page];
}

- (nullable NSArray<PairsOrder *> *)reversedOrders:(NSArray<PairsOrder *> *)value error:(NSError *_Nullable *_Nullable)error {
    return value.reverseObjectEnumerator.allObjects;
}

- (BOOL)addLimit:(int32_t)value result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value + PairsLimit;
    return YES;
}

- (BOOL)nextNote:(nullable NSString *)value result:(NSString *_Nullable *_Nonnull)result error:(NSError *_Nullable *_Nullable)error {
    *result = value == nil ? @"found" : [value isEqualToString:@"found"] ? nil
                                                                         : value;
    return YES;
}

- (nullable NSArray<id> *)nextBuyers:(NSArray<id> *)value error:(NSError *_Nullable *_Nullable)error {
    return [value.reverseObjectEnumerator.allObjects arrayByAddingObject:NSNull.null];
}

- (nullable PolyGlueResult<NSString *, NSNumber *> *)nextOutcome:(PolyGlueResult<NSString *, NSNumber *> *)value error:(NSError *_Nullable *_Nullable)error {
    if (value.isSuccess && [value.value isEqualToString:@"fine"]) {
        return [PolyGlueResult failure:@(PairsLevelHigh)];
    }

    return !value.isSuccess && value.error.integerValue == PairsLevelHigh ? [PolyGlueResult success:@"fine"] : value;
}

- (nullable PolyGlueResult<NSNull *, NSString *> *)nextDone:(PolyGlueResult<NSNull *, NSString *> *)value error:(NSError *_Nullable *_Nullable)error {
    if (value.isSuccess) {
        return [PolyGlueResult failure:@"undone"];
    }

    return [value.error isEqualToString:@"undone"] ? [PolyGlueResult success:nil] : value;
}

- (nullable PolyGlueResult<PairsBuyerPage *, NSString *> *)nextPages:(PolyGlueResult<PairsBuyerPage *, NSString *> *)value error:(NSError *_Nullable *_Nullable)error {
    PairsBuyerPage *page = value.value;
    return page != nil ? [PolyGlueResult success:[self nextPage:page error:error]] : value;
}

- (nullable NSArray<NSNumber *> *)echoCounts:(NSArray<NSNumber *> *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSArray<NSString *> *)echoNames:(NSArray<NSString *> *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSArray<NSArray<NSNumber *> *> *)echoRows:(NSArray<NSArray<NSNumber *> *> *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSSet<NSString *> *)echoTags:(NSSet<NSString *> *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSDictionary<NSString *, NSNumber *> *)echoPrices:(NSDictionary<NSString *, NSNumber *> *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSDictionary<NSString *, NSArray<NSNumber *> *> *)echoGroups:(NSDictionary<NSString *, NSArray<NSNumber *> *> *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PairsPayment *)echoPayment:(PairsPayment *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PairsBuyerPage *)echoPage:(PairsBuyerPage *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PairsOrder *)echoOrder:(PairsOrder *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSArray<id> *)echoBuyers:(NSArray<id> *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PolyGlueResult<NSString *, NSNumber *> *)echoOutcome:(PolyGlueResult<NSString *, NSNumber *> *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PolyGlueResult<NSNull *, NSString *> *)echoDone:(PolyGlueResult<NSNull *, NSString *> *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PolyGlueResult<PairsBuyerPage *, NSString *> *)echoPages:(PolyGlueResult<PairsBuyerPage *, NSString *> *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (BOOL)echoNote:(nullable NSString *)value result:(NSString *_Nullable *_Nonnull)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

@end

NS_ASSUME_NONNULL_END
