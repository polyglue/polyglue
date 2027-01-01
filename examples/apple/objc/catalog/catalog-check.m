#import <polyglue/objc/error.h>
#import <polyglue/objc/result.h>
#import "catalog-book.h"
#import "catalog-box.h"
#import "catalog-constants.h"
#import "catalog-fault.h"
#import "catalog-reader.h"
#import "catalog-shelf.h"
#import "catalog-tag.h"
#import "catalog.h"
#import "objc-catalog-lender.h"
#import "objc-catalog-reader.h"
#import "objc-catalog-sorter.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

static CatalogBook *book(NSString *title, CatalogShelf shelf) {
    return [[CatalogBook alloc] initWithTitle:title shelf:shelf];
}

static void checkConstants(void) {
    CHECK(CatalogLowest == INT64_MIN);
    CHECK(CatalogHighest == UINT64_MAX);
    CHECK(CatalogNegativeZero == 0.0 && signbit(CatalogNegativeZero));
    const float smallest = CatalogSmallest;
    uint32_t bits = 0;
    memcpy(&bits, &smallest, sizeof(bits));
    CHECK(bits == 1);
    CHECK(CatalogOpen == YES);
    CHECK([CatalogGreeting isEqualToString:@"Café"]);
    CHECK(CatalogFavorite == CatalogShelfBack);
    CHECK(CatalogSpecial == CatalogTagSale);
    CHECK([CatalogShelves isEqualToArray:(@[@(CatalogShelfBack), @(CatalogShelfFront)])]);
    CHECK(![CatalogShelves isKindOfClass:[NSMutableArray class]]);
    CHECK([CatalogWords isEqualToArray:(@[@"one", @"two"])]);
    CHECK([CatalogLimits isEqualToArray:(@[@(INT64_MIN), @(INT64_MAX)])]);
    const uint8_t signature[] = {80, 0, 255};
    const uint8_t header[] = {0, 255};
    CHECK([CatalogSignature isEqualToData:[NSData dataWithBytes:signature length:sizeof(signature)]] && ![CatalogSignature isKindOfClass:[NSMutableData class]]);
    CHECK([CatalogHeader isEqualToData:[NSData dataWithBytes:header length:sizeof(header)]]);
    CHECK([CatalogRetries isEqualToNumber:@3] && CatalogSilence == nil && CatalogFloor.longLongValue == INT64_MIN);
}

static void checkResults(CatalogCatalog *catalog) {
    NSError *error = nil;
    PolyGlueResult *found = [catalog find:@"Dune" error:&error];
    CHECK(found != nil && error == nil && found.isSuccess && [found.value isEqual:book(@"Dune", CatalogShelfBack)]);
    PolyGlueResult *locked = [catalog find:@"Locked" error:&error];
    CHECK(locked != nil && error == nil && !locked.isSuccess && [locked.error isEqual:@(CatalogFaultLocked)] && locked.value == nil);
    CHECK([[catalog find:@"Other" error:&error] isEqual:[PolyGlueResult failure:@(CatalogFaultMissing)]]);

    PolyGlueResult *removed = [catalog remove:@"Dune" error:&error];
    CHECK(removed.isSuccess && [removed isEqual:[PolyGlueResult success:nil]]);
    PolyGlueResult *missing = [catalog remove:@"Emma" error:&error];
    CHECK(!missing.isSuccess && [missing.error isEqual:@(CatalogFaultMissing)]);

    ObjcCatalogLender *lender = [ObjcCatalogLender new];
    int32_t outcome = 0;
    CHECK([catalog borrow:lender title:@"Dune" result:&outcome error:&error] && outcome == 4);
    CHECK([catalog borrow:lender title:@"Emma" result:&outcome error:&error] && outcome == -CatalogFaultLocked);
    CHECK([catalog giveBack:lender title:@"Dune" result:&outcome error:&error] && outcome == 1);
    CHECK([catalog giveBack:lender title:@"Emma" result:&outcome error:&error] && outcome == -CatalogFaultMissing);

    error = nil;
    CHECK(![catalog borrow:lender title:@"Broken" result:&outcome error:&error] && error.code == PolyGlueStatusProviderFailed);
}

static void checkLists(CatalogCatalog *catalog) {
    NSError *error = nil;
    NSArray<CatalogBook *> *books = [catalog booksWithError:&error];
    CHECK([books isEqualToArray:(@[book(@"Dune", CatalogShelfBack), book(@"Emma", CatalogShelfFront)])]);

    int32_t count = 0;
    CHECK([catalog count:books result:&count error:&error] && count == 2);
    CHECK([catalog count:@[] result:&count error:&error] && count == 0);

    error = nil;
    CHECK(![catalog count:(NSArray *)@[books[0], @"not a book"] result:&count error:&error] && error.code == PolyGlueStatusInvalidArgument);

    CatalogBox *box = [[CatalogBox alloc] initWithBooks:books shelves:@[@(CatalogShelfFront), @(CatalogShelfBack)] tags:@[@(CatalogTagFresh)]];
    CatalogBox *packed = [catalog pack:box error:&error];
    CHECK([packed.books isEqualToArray:(@[books[1], books[0]])]);
    CHECK([packed.shelves isEqualToArray:(@[@(CatalogShelfBack), @(CatalogShelfFront)])]);
    CHECK([packed.tags isEqualToArray:(@[@(CatalogTagFresh), @(CatalogTagSale)])]);

    NSArray<NSNumber *> *tags = [catalog tags:@[@(CatalogShelfFront), @(CatalogShelfBack)] error:&error];
    CHECK([tags isEqualToArray:(@[@(CatalogTagFresh), @(CatalogTagSale)])]);

    error = nil;
    CHECK([catalog tags:@[@99] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
    error = nil;
    CHECK([catalog invalidShelvesWithError:&error] == nil && error.code == PolyGlueStatusInvalidDescriptor);

    NSArray<NSArray<CatalogBook *> *> *groups = @[books, @[], @[books[1]]];
    NSArray *firsts = [catalog groups:groups error:&error];
    CHECK(firsts.count == 3 && [firsts[0] isEqual:books[0]] && firsts[1] == [NSNull null] && [firsts[2] isEqual:books[1]]);

    ObjcCatalogSorter *sorter = [ObjcCatalogSorter new];
    NSArray<CatalogBook *> *ordered = [catalog order:sorter books:@[books[1], books[0]] error:&error];
    CHECK([ordered isEqualToArray:(@[books[0], books[1]])]);
}

static void checkReferences(CatalogCatalog *catalog) {
    NSError *error = nil;
    CatalogBook *dune = book(@"Dune", CatalogShelfBack);
    int32_t total = 0;
    CHECK([catalog visit:@[[[ObjcCatalogReader alloc] initWithWeight:1], [[ObjcCatalogReader alloc] initWithWeight:10]] book:dune result:&total error:&error] && total == 44);

    NSArray<id<CatalogReader>> *readers = [catalog readersWithError:&error];
    CHECK(readers.count == 2);
    CHECK([catalog visit:readers book:dune result:&total error:&error] && total == 12);
    CHECK([catalog visit:@[readers[0], [[ObjcCatalogReader alloc] initWithWeight:100]] book:dune result:&total error:&error] && total == 404);

    // A failed element conversion releases the readers the list had already bound.
    __weak ObjcCatalogReader *released = nil;

    @autoreleasepool {
        ObjcCatalogReader *reader = [[ObjcCatalogReader alloc] initWithWeight:1];
        released = reader;
        error = nil;
        CHECK(![catalog visit:(NSArray *)@[reader, @"not a reader"] book:dune result:&total error:&error] && error.code == PolyGlueStatusInvalidArgument);
    }

    CHECK(released == nil);
}

int main(void) {
    @autoreleasepool {
        checkConstants();
        NSError *error = nil;
        CatalogCatalog *catalog = [CatalogCatalog createWithError:&error];
        CHECK(catalog != nil && error == nil);
        checkResults(catalog);
        checkLists(catalog);
        checkReferences(catalog);
        puts("Objective-C catalog passed");
    }

    return 0;
}
