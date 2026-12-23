#import "objc-model-consumer.h"

#import "objc-model-partner.h"
#import "objc-orders.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcModelConsumer ()

@property(nonatomic, readonly) id<PairsModelPartner> partner;
@property(nonatomic, readonly) ObjcRecorder *recorder;
@property(nonatomic, readonly) ObjcModelPartner *rules;
@property(nonatomic, readonly) PairsOrder *plain;
@property(nonatomic, readonly) PairsOrder *full;
@property(nonatomic, readonly) PairsOrder *repeated;

@end

@implementation ObjcModelConsumer

- (instancetype)initWithPartner:(id<PairsModelPartner>)partner recorder:(ObjcRecorder *)recorder {
    self = [super init];

    if (self != nil) {
        _partner = partner;
        _recorder = recorder;
        _rules = [[ObjcModelPartner alloc] init];
        _plain = ObjcOrders.plain;
        _full = ObjcOrders.full;
        _repeated = ObjcOrders.repeated;
    }

    return self;
}

- (void)verify {
    [self verifyFields];
    [self verifyVariantsAndConstant];
    [self verifyOrders];
    [self verifyNotes];
    [self verifyResults];
}

- (void)verifyFields {
    [self run:[[ObjcTable alloc] initWithIds:@[ @"collections.array.empty", @"collections.array.large" ] values:@[ self.plain.counts, self.full.counts ]]
        next:^id(PairsInt32Array *value) {
          return [self.partner nextCounts:value error:NULL];
        }
        rule:^id(PairsInt32Array *value) {
          return [self.rules nextCounts:value error:NULL];
        }
        echo:^id(PairsInt32Array *value) {
          return [self.partner echoCounts:value error:NULL];
        }];
    [self run:[[ObjcTable alloc] initWithIds:@[ @"collections.list.empty", @"collections.list.large", @"collections.list.duplicates" ] values:@[ self.plain.names, self.full.names, self.repeated.names ]]
        next:^id(NSArray<NSString *> *value) {
          return [self.partner nextNames:value error:NULL];
        }
        rule:^id(NSArray<NSString *> *value) {
          return [self.rules nextNames:value error:NULL];
        }
        echo:^id(NSArray<NSString *> *value) {
          return [self.partner echoNames:value error:NULL];
        }];
    [self run:[[ObjcTable alloc] initWithIds:@[ @"collections.list.nested" ] values:@[ self.plain.rows ]]
        next:^id(NSArray<NSArray<NSNumber *> *> *value) {
          return [self.partner nextRows:value error:NULL];
        }
        rule:^id(NSArray<NSArray<NSNumber *> *> *value) {
          return [self.rules nextRows:value error:NULL];
        }
        echo:^id(NSArray<NSArray<NSNumber *> *> *value) {
          return [self.partner echoRows:value error:NULL];
        }];
    [self run:[[ObjcTable alloc] initWithIds:@[ @"collections.set.empty", @"collections.set.duplicates" ] values:@[ self.plain.tags, self.repeated.tags ]]
        next:^id(NSSet<NSString *> *value) {
          return [self.partner nextTags:value error:NULL];
        }
        rule:^id(NSSet<NSString *> *value) {
          return [self.rules nextTags:value error:NULL];
        }
        echo:^id(NSSet<NSString *> *value) {
          return [self.partner echoTags:value error:NULL];
        }];
    [self run:[[ObjcTable alloc] initWithIds:@[ @"collections.map.empty", @"collections.map.keys" ] values:@[ self.plain.prices, self.repeated.prices ]]
        next:^id(NSDictionary<NSString *, NSNumber *> *value) {
          return [self.partner nextPrices:value error:NULL];
        }
        rule:^id(NSDictionary<NSString *, NSNumber *> *value) {
          return [self.rules nextPrices:value error:NULL];
        }
        echo:^id(NSDictionary<NSString *, NSNumber *> *value) {
          return [self.partner echoPrices:value error:NULL];
        }];
    [self run:[[ObjcTable alloc] initWithIds:@[ @"collections.map.nested" ] values:@[ self.plain.groups ]]
        next:^id(NSDictionary<NSString *, NSArray<NSNumber *> *> *value) {
          return [self.partner nextGroups:value error:NULL];
        }
        rule:^id(NSDictionary<NSString *, NSArray<NSNumber *> *> *value) {
          return [self.rules nextGroups:value error:NULL];
        }
        echo:^id(NSDictionary<NSString *, NSArray<NSNumber *> *> *value) {
          return [self.partner echoGroups:value error:NULL];
        }];
    [self run:[[ObjcTable alloc] initWithIds:@[ @"named-types.record.defaults", @"named-types.record.nested", @"" ] values:@[ self.plain, self.full, self.repeated ]]
        next:^id(PairsOrder *value) {
          return [self.partner nextOrder:value error:NULL];
        }
        rule:^id(PairsOrder *value) {
          return [self.rules nextOrder:value error:NULL];
        }
        echo:^id(PairsOrder *value) {
          return [self.partner echoOrder:value error:NULL];
        }];
    [self run:[[ObjcTable alloc] initWithIds:@[ @"", @"named-types.generic.instantiation" ] values:@[ self.plain.page, self.full.page ]]
        next:^id(PairsPageBuyer *value) {
          return [self.partner nextPage:value error:NULL];
        }
        rule:^id(PairsPageBuyer *value) {
          return [self.rules nextPage:value error:NULL];
        }
        echo:^id(PairsPageBuyer *value) {
          return [self.partner echoPage:value error:NULL];
        }];
}

- (void)verifyVariantsAndConstant {
    [self run:[[ObjcTable alloc] initWithIds:@[ @"named-types.variant.payload-free", @"named-types.variant.payload", @"" ] values:@[ [PairsPayment cash], [PairsPayment card:@"paid"], [PairsPayment card:@"blue"] ]]
        next:^id(PairsPayment *value) {
          return [self.partner nextPayment:value error:NULL];
        }
        rule:^id(PairsPayment *value) {
          return [self.rules nextPayment:value error:NULL];
        }
        echo:^id(PairsPayment *value) {
          return [self.partner echoPayment:value error:NULL];
        }];
    int32_t raised = 0;
    [self.recorder require:[self.partner addLimit:1 result:&raised error:NULL] && raised == PairsLimit + 1 id:@"named-types.constant.value" usage:@"input-output"];
    [self.recorder require:[self.partner addLimit:-PairsLimit result:&raised error:NULL] && raised == 0 id:@"named-types.constant.value" usage:@"round-trip"];
}

// The orders hold every collection and model as a field, and here they are the elements of a list.
- (void)verifyOrders {
    NSArray<PairsOrder *> *reversed = [self.partner reversedOrders:@[ self.plain, self.full, self.repeated ] error:NULL];
    const BOOL same = [reversed isEqualToArray:@[ self.repeated, self.full, self.plain ]];
    NSArray<NSString *> *cases = @[
        @"collections.array.empty", @"collections.array.large", @"collections.list.empty", @"collections.list.large", @"collections.list.duplicates", @"collections.list.nested",
        @"collections.set.empty", @"collections.set.duplicates", @"collections.map.empty", @"collections.map.keys", @"collections.map.nested",
        @"named-types.record.nested", @"named-types.record.defaults", @"named-types.variant.payload", @"named-types.variant.payload-free", @"named-types.constant.value", @"named-types.generic.instantiation"
    ];

    for (NSString *name in cases) {
        [self.recorder require:same id:name usage:@"record-and-collection"];
    }
}

- (void)verifyNotes {
    [self verifyNote:nil next:@"found" id:@"optional-result.optional.missing"];
    [self verifyNote:@"" next:@"" id:@""];
    [self verifyNote:@"found" next:nil id:@"optional-result.optional.present"];
}

- (void)verifyNote:(nullable NSString *)note next:(nullable NSString *)expected id:(NSString *)caseId {
    NSString *next = @"unset";
    NSString *echoed = @"unset";
    const BOOL answered = [self.partner nextNote:note result:&next error:NULL];
    [self.recorder require:answered && [ObjcTable value:next isSame:expected] id:caseId usage:@"input-output"];
    const BOOL returned = [self.partner echoNote:note result:&echoed error:NULL];
    [self.recorder require:returned && [ObjcTable value:echoed isSame:note] id:caseId usage:@"round-trip"];
}

- (void)verifyResults {
    [self run:[[ObjcTable alloc] initWithIds:@[ @"optional-result.optional.nested" ] values:@[ @[ NSNull.null, self.plain.buyer ] ]]
        next:^id(NSArray<id> *value) {
          return [self.partner nextBuyers:value error:NULL];
        }
        rule:^id(NSArray<id> *value) {
          return [self.rules nextBuyers:value error:NULL];
        }
        echo:^id(NSArray<id> *value) {
          return [self.partner echoBuyers:value error:NULL];
        }];
    [self run:[[ObjcTable alloc] initWithIds:@[ @"optional-result.result.success", @"", @"optional-result.result.error" ] values:@[ [PairsStringLevelResult successWithValue:@"fine"], [PairsStringLevelResult failureWithError:PairsLevelLow], [PairsStringLevelResult failureWithError:PairsLevelHigh] ]]
        next:^id(PairsStringLevelResult *value) {
          return [self.partner nextOutcome:value error:NULL];
        }
        rule:^id(PairsStringLevelResult *value) {
          return [self.rules nextOutcome:value error:NULL];
        }
        echo:^id(PairsStringLevelResult *value) {
          return [self.partner echoOutcome:value error:NULL];
        }];
    [self run:[[ObjcTable alloc] initWithIds:@[ @"", @"optional-result.result.void-success" ] values:@[ [PairsVoidStringResult failureWithError:@"undone"], [PairsVoidStringResult success] ]]
        next:^id(PairsVoidStringResult *value) {
          return [self.partner nextDone:value error:NULL];
        }
        rule:^id(PairsVoidStringResult *value) {
          return [self.rules nextDone:value error:NULL];
        }
        echo:^id(PairsVoidStringResult *value) {
          return [self.partner echoDone:value error:NULL];
        }];
    [self run:[[ObjcTable alloc] initWithIds:@[ @"", @"optional-result.result.nested" ] values:@[ [PairsPageBuyerStringResult failureWithError:@"closed"], [PairsPageBuyerStringResult successWithValue:self.full.page] ]]
        next:^id(PairsPageBuyerStringResult *value) {
          return [self.partner nextPages:value error:NULL];
        }
        rule:^id(PairsPageBuyerStringResult *value) {
          return [self.rules nextPages:value error:NULL];
        }
        echo:^id(PairsPageBuyerStringResult *value) {
          return [self.partner echoPages:value error:NULL];
        }];
}

- (void)run:(ObjcTable *)table next:(id _Nullable (^)(id value))next rule:(id _Nullable (^)(id value))rule echo:(id _Nullable (^)(id value))echo {
    for (NSUInteger index = 0; index < table.values.count; ++index) {
        id value = table.values[index];
        id expected = rule(value);
        [self.recorder require:expected != nil && [ObjcTable value:next(value) isSame:expected] id:table.ids[index] usage:@"input-output"];
        [self.recorder require:[ObjcTable value:echo(value) isSame:value] id:table.ids[index] usage:@"round-trip"];
    }
}

@end

NS_ASSUME_NONNULL_END
