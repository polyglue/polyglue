#import "objc-model-partner.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcModelPartner

- (nullable PairsInt32Array *)nextCounts:(PairsInt32Array *)value error:(NSError *_Nullable *_Nullable)error {
    NSMutableData *values = [NSMutableData dataWithLength:(value.count + 1) * sizeof(int32_t)];
    int32_t *items = values.mutableBytes;

    for (NSUInteger index = 0; index < value.count; ++index) {
        items[index] = [value valueAtIndex:value.count - 1 - index];
    }

    items[value.count] = 9;
    return [[PairsInt32Array alloc] initWithValues:items count:value.count + 1 error:error];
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

- (nullable PairsPageBuyer *)nextPage:(PairsPageBuyer *)value error:(NSError *_Nullable *_Nullable)error {
    PairsBuyer *last = [[PairsBuyer alloc] initWithName:@"last" level:PairsLevelHigh];
    return [[PairsPageBuyer alloc] initWithItems:[value.items arrayByAddingObject:last] next:value.next + 1];
}

- (nullable PairsOrder *)nextOrder:(PairsOrder *)value error:(NSError *_Nullable *_Nullable)error {
    PairsInt32Array *counts = [self nextCounts:value.counts error:error];

    if (counts == nil) {
        return nil;
    }

    NSArray<NSString *> *names = [self nextNames:value.names error:error];
    NSArray<NSArray<NSNumber *> *> *rows = [self nextRows:value.rows error:error];
    NSSet<NSString *> *tags = [self nextTags:value.tags error:error];
    NSDictionary<NSString *, NSNumber *> *prices = [self nextPrices:value.prices error:error];
    NSDictionary<NSString *, NSArray<NSNumber *> *> *groups = [self nextGroups:value.groups error:error];
    PairsPayment *payment = [self nextPayment:value.payment error:error];
    PairsPageBuyer *page = [self nextPage:value.page error:error];
    return [PairsOrder makeWithBuyer:value.buyer counts:counts names:names rows:rows tags:tags prices:prices groups:groups payment:payment page:page configure:nil];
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

- (nullable PairsStringLevelResult *)nextOutcome:(PairsStringLevelResult *)value error:(NSError *_Nullable *_Nullable)error {
    if (value.isSuccess && [value.value isEqualToString:@"fine"]) {
        return [PairsStringLevelResult failureWithError:PairsLevelHigh];
    }

    return !value.isSuccess && value.error == PairsLevelHigh ? [PairsStringLevelResult successWithValue:@"fine"] : value;
}

- (nullable PairsVoidStringResult *)nextDone:(PairsVoidStringResult *)value error:(NSError *_Nullable *_Nullable)error {
    if (value.isSuccess) {
        return [PairsVoidStringResult failureWithError:@"undone"];
    }

    return [value.error isEqualToString:@"undone"] ? [PairsVoidStringResult success] : value;
}

- (nullable PairsPageBuyerStringResult *)nextPages:(PairsPageBuyerStringResult *)value error:(NSError *_Nullable *_Nullable)error {
    PairsPageBuyer *page = value.value;
    return page != nil ? [PairsPageBuyerStringResult successWithValue:[self nextPage:page error:error]] : value;
}

- (nullable PairsInt32Array *)echoCounts:(PairsInt32Array *)value error:(NSError *_Nullable *_Nullable)error {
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

- (nullable PairsPageBuyer *)echoPage:(PairsPageBuyer *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PairsOrder *)echoOrder:(PairsOrder *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSArray<id> *)echoBuyers:(NSArray<id> *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PairsStringLevelResult *)echoOutcome:(PairsStringLevelResult *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PairsVoidStringResult *)echoDone:(PairsVoidStringResult *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable PairsPageBuyerStringResult *)echoPages:(PairsPageBuyerStringResult *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (BOOL)echoNote:(nullable NSString *)value result:(NSString *_Nullable *_Nonnull)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

@end

NS_ASSUME_NONNULL_END
