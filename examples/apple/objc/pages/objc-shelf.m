#import "objc-shelf.h"

@implementation ObjcShelf

- (PolyGluePagesPageUser *)reverse:(PolyGluePagesPageUser *)page error:(NSError **)error {
    (void)error;
    NSArray<PolyGluePagesUser *> *items = page.items.reverseObjectEnumerator.allObjects;
    return [[PolyGluePagesPageUser alloc] initWithItems:items page:page.page + 1 total:page.total];
}

@end
