#import <polyglue/objc/error.h>
#import "ledger-account.h"
#import "ledger-error.h"
#import "ledger-field-value.h"
#import "ledger-poly-glue-value.h"
#import "ledger-tier.h"
#import "ledger.h"
#import "objc-ledger-auditor.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

static void checkSets(LedgerLedger *ledger) {
    NSError *error = nil;
    NSString *composed = @"café";
    NSString *decomposed = @"café";
    NSSet<NSString *> *tags = [ledger tags:[NSSet setWithObjects:composed, decomposed, @"", nil] error:&error];
    CHECK(error == nil && tags.count == 4);
    CHECK([tags containsObject:composed] && [tags containsObject:decomposed] && [tags containsObject:@""] && [tags containsObject:@"seen"]);

    NSSet<NSNumber *> *switches = [ledger switches:[NSSet setWithObject:@YES] error:&error];
    CHECK([switches isEqualToSet:[NSSet setWithObject:@NO]]);
    CHECK([[ledger switches:[NSSet set] error:&error] count] == 0);

    NSSet<NSNumber *> *wide = [ledger wide:[NSSet setWithObjects:@0ULL, @(UINT64_MAX - 1), nil] error:&error];
    CHECK(wide.count == 3 && [wide containsObject:@(UINT64_MAX)] && [wide containsObject:@(UINT64_MAX - 1)]);

    NSSet<NSNumber *> *tiers = [ledger tiers:[NSSet setWithObject:@(LedgerTierBasic)] error:&error];
    CHECK([tiers isEqualToSet:[NSSet setWithObject:@(LedgerTierGold)]]);
    CHECK(error == nil);

    CHECK([ledger tiers:[NSSet setWithObject:@9] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
    error = nil;
    CHECK([ledger switches:[NSSet setWithObject:@1] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
    error = nil;
    NSSet *mixed = [NSSet setWithObjects:@"text", @1, nil];
    CHECK([ledger tags:mixed error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
    error = nil;
    CHECK([ledger wide:[NSSet setWithObject:@(-1)] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
    error = nil;

}

static void checkMaps(LedgerLedger *ledger) {
    NSError *error = nil;
    NSDictionary<NSString *, NSNumber *> *totals = [ledger totals:@{@"rent": @(INT64_C(-5)), @"food": @7} error:&error];
    CHECK([totals isEqualToDictionary:(@{@"rent": @(INT64_C(-10)), @"food": @14, @"total": @2})]);

    NSDictionary<NSNumber *, NSSet<NSString *> *> *groups = [ledger groups:@{@1: [NSSet setWithObject:@"a"], @-1: [NSSet set]} error:&error];
    CHECK(groups.count == 2 && [groups[@2] isEqualToSet:([NSSet setWithObjects:@"a", @"x", nil])] && [groups[@0] isEqualToSet:[NSSet setWithObject:@"x"]]);

    LedgerAccount *plain = [[LedgerAccount alloc] initWithNumber:41 tags:[NSSet setWithObject:@"main"] limits:@{@(LedgerTierBasic): @100} notes:nil];
    NSDictionary<NSString *, LedgerAccount *> *accounts = [ledger accounts:@{@"main": plain} error:&error];
    CHECK(accounts.count == 1 && accounts[@"main"].number == 42 && [accounts[@"main"].tags isEqualToSet:plain.tags] && accounts[@"main"].notes == nil);

    LedgerAccount *fresh = [ledger update:plain error:&error];
    CHECK([fresh.tags isEqualToSet:([NSSet setWithObjects:@"main", @"updated", nil])]);
    CHECK([fresh.limits isEqualToDictionary:(@{@(LedgerTierBasic): @100, @(LedgerTierGold): @200})]);
    CHECK([fresh.notes isEqualToDictionary:@{@"fresh": @1}]);

    LedgerAccount *noted = [[LedgerAccount alloc] initWithNumber:1 tags:[NSSet set] limits:@{} notes:@{@"kept": @3, @"empty": [NSNull null]}];
    LedgerAccount *seen = [ledger update:noted error:&error];
    CHECK([seen.notes isEqualToDictionary:(@{@"kept": @3, @"empty": [NSNull null], @"seen": [NSNull null]})]);
    CHECK([seen isEqual:[[LedgerAccount alloc] initWithNumber:1 tags:[NSSet setWithObject:@"updated"] limits:@{@(LedgerTierGold): @0, @(LedgerTierBasic): @0} notes:seen.notes]]);
    CHECK(error == nil);

    NSDictionary *textValue = @{@"bad": @"text"};
    CHECK([ledger totals:textValue error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
    error = nil;
    NSDictionary *numberKey = @{@1: @1};
    CHECK([ledger totals:numberKey error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
    error = nil;
}

static void checkOverloadsAndNames(LedgerLedger *ledger) {
    NSError *error = nil;
    CHECK([[ledger findByNumber:12 error:&error] isEqualToString:@"#12"]);

    int64_t length = 0;
    CHECK([ledger findByName:@"four" result:&length error:&error] && length == 4);

    LedgerError *failure = [[LedgerError alloc] initWithCode:2 message:@"oops"];
    LedgerFieldValue *field = [[LedgerFieldValue alloc] initWithName:@"name"];
    LedgerPolyGlueValue *value = [[LedgerPolyGlueValue alloc] initWithAmount:40];
    CHECK([[ledger describe:failure field:field value:value error:&error] isEqualToString:@"oops/name/42"]);
    CHECK(error == nil);
}

static void checkAuditor(LedgerLedger *ledger) {
    NSError *error = nil;
    int64_t result = 0;
    CHECK([ledger audit:[[ObjcLedgerAuditor alloc] init] totals:@{@"a": @2, @"b": @3} result:&result error:&error] && result == 53);
    CHECK(error == nil);
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        LedgerLedger *ledger = [LedgerLedger createWithError:&error];
        CHECK(ledger != nil && error == nil);
        checkSets(ledger);
        checkMaps(ledger);
        checkOverloadsAndNames(ledger);
        checkAuditor(ledger);
        puts("Objective-C sets, maps and overloads passed");
    }

    return 0;
}
