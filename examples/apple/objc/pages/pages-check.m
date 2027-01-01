#import "pages-directory.h"
#import "pages-page-int-32.h"
#import "pages-page-page-int-32.h"
#import "pages-page-status.h"
#import "pages-page-string.h"
#import "pages-pair-status-user.h"
#import "pages-pair-user-status.h"
#import "pages-report.h"
#import "pages-status.h"
#import "pages-user-page.h"
#import "pages-user.h"
#import "objc-shelf.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

// Each concrete instance is its own Objective-C class named after the C name, such as PageUser for Page<User>.
int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        PagesDirectory *directory = [PagesDirectory createWithError:&error];
        CHECK(error == nil && directory != nil);

        PagesUserPage *users = [directory users:4 error:&error];
        CHECK(error == nil && users.page == 4 && users.total == 2 && users.items.count == 2 && [users.items[1].name isEqualToString:@"Bob"]);

        PagesPageString *labels = [directory labelsWithError:&error];
        CHECK(labels.page == 1 && [labels.items isEqualToArray:(@[@"a", @"", @"c"])]);

        PagesUser *eve = [[PagesUser alloc] initWithId:9 name:@"Eve"];
        PagesPairUserStatus *left = [[PagesPairUserStatus alloc] initWithFirst:eve second:PagesStatusBlocked];
        PagesPairStatusUser *swapped = [directory pair:left error:&error];
        CHECK(swapped.first == PagesStatusBlocked && swapped.second.id == 9 && [swapped.second.name isEqualToString:@"Eve"]);

        PagesPageStatus *statuses = [[PagesPageStatus alloc] initWithItems:@[@(PagesStatusActive), @(PagesStatusBlocked)] page:1 total:2];
        PagesPageInt32 *inner = [[PagesPageInt32 alloc] initWithItems:@[@1, @2] page:3 total:2];
        PagesPagePageInt32 *nested = [[PagesPagePageInt32 alloc] initWithItems:@[inner] page:1 total:1];
        PagesReport *report = [[PagesReport alloc] initWithStatuses:statuses latest:users nested:nested];
        PagesReport *copy = [directory report:report error:&error];
        CHECK(error == nil && [copy isEqual:report] && copy.nested.items[0].page == 3);

        PagesUserPage *flipped = [directory flip:[[ObjcShelf alloc] init] page:users error:&error];
        CHECK(error == nil && flipped.page == 5 && [flipped.items[0].name isEqualToString:@"Bob"]);
        printf("Objective-C generics passed\n");
    }

    return EXIT_SUCCESS;
}
