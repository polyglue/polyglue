#import "objc-shelf.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

// Each concrete instance is its own Objective-C class named after the C name, such as PageUser for Page<User>.
int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        PolyGluePagesDirectory *directory = [PolyGluePagesDirectory createWithError:&error];
        CHECK(error == nil && directory != nil);

        PolyGluePagesPageUser *users = [directory users:4 error:&error];
        CHECK(error == nil && users.page == 4 && users.total == 2 && users.items.count == 2 && [users.items[1].name isEqualToString:@"Bob"]);

        PolyGluePagesPageString *labels = [directory labelsWithError:&error];
        CHECK(labels.page == 1 && [labels.items isEqualToArray:(@[@"a", @"", @"c"])]);

        PolyGluePagesUser *eve = [[PolyGluePagesUser alloc] initWithId:9 name:@"Eve"];
        PolyGluePagesPairUserEnumStatus *left = [[PolyGluePagesPairUserEnumStatus alloc] initWithFirst:eve second:PolyGluePagesStatusBlocked];
        PolyGluePagesPairEnumStatusUser *swapped = [directory pair:left error:&error];
        CHECK(swapped.first == PolyGluePagesStatusBlocked && swapped.second.id == 9 && [swapped.second.name isEqualToString:@"Eve"]);

        PolyGluePagesPageEnumStatus *statuses = [[PolyGluePagesPageEnumStatus alloc] initWithItems:@[@(PolyGluePagesStatusActive), @(PolyGluePagesStatusBlocked)] page:1 total:2];
        PolyGluePagesPageInt32 *inner = [[PolyGluePagesPageInt32 alloc] initWithItems:@[@1, @2] page:3 total:2];
        PolyGluePagesPagePageInt32 *nested = [[PolyGluePagesPagePageInt32 alloc] initWithItems:@[inner] page:1 total:1];
        PolyGluePagesReport *report = [[PolyGluePagesReport alloc] initWithStatuses:statuses latest:users nested:nested];
        PolyGluePagesReport *copy = [directory report:report error:&error];
        CHECK(error == nil && [copy isEqual:report] && copy.nested.items[0].page == 3);

        PolyGluePagesPageUser *flipped = [directory flip:[[ObjcShelf alloc] init] page:users error:&error];
        CHECK(error == nil && flipped.page == 5 && [flipped.items[0].name isEqualToString:@"Bob"]);
        printf("Objective-C generics passed\n");
    }

    return EXIT_SUCCESS;
}
