#import "objc-shelf.h"

@implementation ObjcShelf

- (PagesPageUser *)reverse:(PagesPageUser *)page error:(NSError **)error {
    (void)error;
    NSArray<PagesUser *> *items = page.items.reverseObjectEnumerator.allObjects;
    return [[PagesPageUser alloc] initWithItems:items page:page.page + 1 total:page.total];
}

@end
