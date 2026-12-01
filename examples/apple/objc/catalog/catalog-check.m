#import "objc-catalog-lender.h"
#import "objc-catalog-reader.h"
#import "objc-catalog-sorter.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

static PolyGlueCatalogBook *book(NSString *title, PolyGlueCatalogShelf shelf) {
    return [[PolyGlueCatalogBook alloc] initWithTitle:title shelf:shelf];
}

static void checkConstants(void) {
    CHECK(PolyGlueCatalogLowest == INT64_MIN);
    CHECK(PolyGlueCatalogHighest == UINT64_MAX);
    CHECK(PolyGlueCatalogNegativeZero == 0.0 && signbit(PolyGlueCatalogNegativeZero));
    const float smallest = PolyGlueCatalogSmallest;
    uint32_t bits = 0;
    memcpy(&bits, &smallest, sizeof(bits));
    CHECK(bits == 1);
    CHECK(PolyGlueCatalogOpen == YES);
    CHECK([PolyGlueCatalogGreeting isEqualToString:@"Café"]);
    CHECK(PolyGlueCatalogFavorite == PolyGlueCatalogShelfBack);
    CHECK(PolyGlueCatalogSpecial == PolyGlueCatalogTagSale);
    CHECK([PolyGlueCatalogShelves isEqualToArray:(@[@(PolyGlueCatalogShelfBack), @(PolyGlueCatalogShelfFront)])]);
    CHECK(![PolyGlueCatalogShelves isKindOfClass:[NSMutableArray class]]);
    CHECK([PolyGlueCatalogWords isEqualToArray:(@[@"one", @"two"])]);
    CHECK(PolyGlueCatalogLimits.count == 2 && [PolyGlueCatalogLimits valueAtIndex:0] == INT64_MIN && [PolyGlueCatalogLimits valueAtIndex:1] == INT64_MAX);
}

static void checkResults(PolyGlueCatalogCatalog *catalog) {
    NSError *error = nil;
    PolyGlueCatalogBookFaultResult *found = [catalog find:@"Dune" error:&error];
    CHECK(found != nil && error == nil && found.isSuccess && [found.value isEqual:book(@"Dune", PolyGlueCatalogShelfBack)]);
    PolyGlueCatalogBookFaultResult *locked = [catalog find:@"Locked" error:&error];
    CHECK(locked != nil && error == nil && !locked.isSuccess && locked.error == PolyGlueCatalogFaultLocked && locked.value == nil);
    CHECK([[catalog find:@"Other" error:&error] isEqual:[PolyGlueCatalogBookFaultResult failureWithError:PolyGlueCatalogFaultMissing]]);

    PolyGlueCatalogVoidFaultResult *removed = [catalog remove:@"Dune" error:&error];
    CHECK(removed.isSuccess && [removed isEqual:[PolyGlueCatalogVoidFaultResult success]]);
    PolyGlueCatalogVoidFaultResult *missing = [catalog remove:@"Emma" error:&error];
    CHECK(!missing.isSuccess && missing.error == PolyGlueCatalogFaultMissing);

    ObjcCatalogLender *lender = [ObjcCatalogLender new];
    int32_t outcome = 0;
    CHECK([catalog borrow:lender title:@"Dune" result:&outcome error:&error] && outcome == 4);
    CHECK([catalog borrow:lender title:@"Emma" result:&outcome error:&error] && outcome == -PolyGlueCatalogFaultLocked);
    CHECK([catalog giveBack:lender title:@"Dune" result:&outcome error:&error] && outcome == 1);
    CHECK([catalog giveBack:lender title:@"Emma" result:&outcome error:&error] && outcome == -PolyGlueCatalogFaultMissing);

    error = nil;
    CHECK(![catalog borrow:lender title:@"Broken" result:&outcome error:&error] && error.code == PolyGlueStatusProviderFailed);
}

static void checkLists(PolyGlueCatalogCatalog *catalog) {
    NSError *error = nil;
    NSArray<PolyGlueCatalogBook *> *books = [catalog booksWithError:&error];
    CHECK([books isEqualToArray:(@[book(@"Dune", PolyGlueCatalogShelfBack), book(@"Emma", PolyGlueCatalogShelfFront)])]);

    int32_t count = 0;
    CHECK([catalog count:books result:&count error:&error] && count == 2);
    CHECK([catalog count:@[] result:&count error:&error] && count == 0);

    error = nil;
    CHECK(![catalog count:(NSArray *)@[books[0], @"not a book"] result:&count error:&error] && error.code == PolyGlueStatusInvalidArgument);

    PolyGlueCatalogBox *box = [[PolyGlueCatalogBox alloc] initWithBooks:books shelves:@[@(PolyGlueCatalogShelfFront), @(PolyGlueCatalogShelfBack)] tags:@[@(PolyGlueCatalogTagFresh)]];
    PolyGlueCatalogBox *packed = [catalog pack:box error:&error];
    CHECK([packed.books isEqualToArray:(@[books[1], books[0]])]);
    CHECK([packed.shelves isEqualToArray:(@[@(PolyGlueCatalogShelfBack), @(PolyGlueCatalogShelfFront)])]);
    CHECK([packed.tags isEqualToArray:(@[@(PolyGlueCatalogTagFresh), @(PolyGlueCatalogTagSale)])]);

    NSArray<NSNumber *> *tags = [catalog tags:@[@(PolyGlueCatalogShelfFront), @(PolyGlueCatalogShelfBack)] error:&error];
    CHECK([tags isEqualToArray:(@[@(PolyGlueCatalogTagFresh), @(PolyGlueCatalogTagSale)])]);

    error = nil;
    CHECK([catalog tags:@[@99] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
    error = nil;
    CHECK([catalog invalidShelvesWithError:&error] == nil && error.code == PolyGlueStatusInvalidDescriptor);

    NSArray<NSArray<PolyGlueCatalogBook *> *> *groups = @[books, @[], @[books[1]]];
    NSArray *firsts = [catalog groups:groups error:&error];
    CHECK(firsts.count == 3 && [firsts[0] isEqual:books[0]] && firsts[1] == [NSNull null] && [firsts[2] isEqual:books[1]]);

    ObjcCatalogSorter *sorter = [ObjcCatalogSorter new];
    NSArray<PolyGlueCatalogBook *> *ordered = [catalog order:sorter books:@[books[1], books[0]] error:&error];
    CHECK([ordered isEqualToArray:(@[books[0], books[1]])]);
}

static void checkReferences(PolyGlueCatalogCatalog *catalog) {
    NSError *error = nil;
    PolyGlueCatalogBook *dune = book(@"Dune", PolyGlueCatalogShelfBack);
    int32_t total = 0;
    CHECK([catalog visit:@[[[ObjcCatalogReader alloc] initWithWeight:1], [[ObjcCatalogReader alloc] initWithWeight:10]] book:dune result:&total error:&error] && total == 44);

    NSArray<id<PolyGlueCatalogReader>> *readers = [catalog readersWithError:&error];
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
        PolyGlueCatalogCatalog *catalog = [PolyGlueCatalogCatalog createWithError:&error];
        CHECK(catalog != nil && error == nil);
        checkResults(catalog);
        checkLists(catalog);
        checkReferences(catalog);
        puts("Objective-C catalog passed");
    }

    return 0;
}
