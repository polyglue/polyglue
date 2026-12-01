#import "objc-catalog-sorter.h"

@implementation ObjcCatalogSorter

- (NSArray<PolyGlueCatalogBook *> *)sort:(NSArray<PolyGlueCatalogBook *> *)books shelves:(NSArray<NSNumber *> *)shelves error:(NSError **)error {
    (void)error;
    NSMutableArray<PolyGlueCatalogBook *> *sorted = [NSMutableArray array];

    for (NSNumber *shelf in shelves) {
        for (PolyGlueCatalogBook *book in books) {
            if (book.shelf == (PolyGlueCatalogShelf)shelf.intValue) {
                [sorted addObject:book];
            }
        }
    }

    return sorted;
}

@end
