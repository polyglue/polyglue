#import "objc-catalog-sorter.h"

#import "catalog-book.h"
#import "catalog-shelf.h"

@implementation ObjcCatalogSorter

- (NSArray<CatalogBook *> *)sort:(NSArray<CatalogBook *> *)books shelves:(NSArray<NSNumber *> *)shelves error:(NSError **)error {
    (void)error;
    NSMutableArray<CatalogBook *> *sorted = [NSMutableArray array];

    for (NSNumber *shelf in shelves) {
        for (CatalogBook *book in books) {
            if (book.shelf == (CatalogShelf)shelf.intValue) {
                [sorted addObject:book];
            }
        }
    }

    return sorted;
}

@end
