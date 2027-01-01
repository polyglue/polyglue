#import "objc-shelf.h"

#import "pages-user-page.h"
#import "pages-user.h"

@implementation ObjcShelf

- (PagesUserPage *)reverse:(PagesUserPage *)page error:(NSError **)error {
    (void)error;
    NSArray<PagesUser *> *items = page.items.reverseObjectEnumerator.allObjects;
    return [[PagesUserPage alloc] initWithItems:items page:page.page + 1 total:page.total];
}

@end
