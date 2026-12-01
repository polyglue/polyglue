@import KitchenBindings;
@import PantryBindings;

#import "objc-scale.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        PolyGlueKitchenKitchen *kitchen = [PolyGlueKitchenKitchen createWithError:&error];
        CHECK(kitchen != nil);

        PolyGluePantryItem *flour = [[PolyGluePantryItem alloc] initWithName:@"flour" grams:100];
        PolyGluePantryItem *salt = [[PolyGluePantryItem alloc] initWithName:@"salt" grams:5];
        PolyGlueKitchenPortion *portion = [PolyGlueKitchenPortion makeWithItem:flour measure:PolyGluePantryMeasureGram diet:PolyGluePantryDietVegan extras:@[salt] configure:nil];
        PolyGlueKitchenPortion *cooked = [kitchen cook:portion error:&error];
        CHECK(cooked != nil && cooked.item.grams == 200 && cooked.measure == PolyGluePantryMeasurePiece);
        CHECK(cooked.diet == (PolyGluePantryDietVegan | PolyGluePantryDietGluten) && cooked.extras.count == 2 && [cooked.spare.name isEqualToString:@"salt"]);

        int32_t weight = 0;
        CHECK([kitchen weigh:[[ObjcScale alloc] init] item:salt result:&weight error:&error] && weight == 100);

        id<PolyGluePantryScale> scale = [kitchen scaleWithError:&error];
        CHECK(scale != nil && [scale weigh:flour result:&weight error:&error] && weight == 105);
        CHECK([kitchen weigh:scale item:flour result:&weight error:&error] && weight == 1050);
        printf("Objective-C linked modules passed\n");
    }

    return 0;
}
