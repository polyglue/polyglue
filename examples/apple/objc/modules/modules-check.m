@import Kitchen;
@import Pantry;

#import <polyglue/objc/data.h>
#import <polyglue/objc/service-registry.h>
#import "objc-scale.h"
#import "objc-tare-scale.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        KitchenKitchen *kitchen = [KitchenKitchen createWithError:&error];
        CHECK(kitchen != nil);

        PantryItem *flour = [[PantryItem alloc] initWithName:@"flour" grams:100];
        PantryItem *salt = [[PantryItem alloc] initWithName:@"salt" grams:5];
        KitchenPortion *portion = [[KitchenPortion alloc] initWithItem:flour measure:PantryMeasureGram diet:PantryDietVegan extras:@[salt] spare:nil];
        KitchenPortion *cooked = [kitchen cook:portion error:&error];
        CHECK(cooked != nil && cooked.item.grams == 200 && cooked.measure == PantryMeasurePiece);
        CHECK(cooked.diet == (PantryDietVegan | PantryDietGluten) && cooked.extras.count == 2 && [cooked.spare.name isEqualToString:@"salt"]);

        int32_t weight = 0;
        CHECK([kitchen weigh:[[ObjcScale alloc] init] item:salt result:&weight error:&error] && weight == 100);

        id<PantryScale> scale = [kitchen scaleWithError:&error];
        CHECK(scale != nil && [scale weigh:flour result:&weight error:&error] && weight == 105);
        CHECK([kitchen weigh:scale item:flour result:&weight error:&error] && weight == 1050);
        PantryScore *counted = [kitchen visit:[[PantryScore alloc] initWithValue:80 visits:2] error:&error];
        CHECK(counted != nil && counted.value == 80 && counted.visits == 3);
        KitchenTallyPortion *recounted = [kitchen recount:[[KitchenTallyPortion alloc] initWithValue:portion visits:4] error:&error];
        CHECK(recounted != nil && recounted.visits == 5 && recounted.value.item.grams == 100);
        KitchenTallyOptionalPortion *last = [kitchen latest:[[KitchenTallyListPortion alloc] initWithValue:@[portion, cooked] visits:2] error:&error];
        CHECK(last != nil && last.visits == 2 && last.value.item.grams == 200);
        KitchenTallyOptionalPortion *none = [kitchen latest:[[KitchenTallyListPortion alloc] initWithValue:@[] visits:0] error:&error];
        CHECK(none != nil && none.value == nil);
        KitchenTallyScale *relayed = [kitchen relay:[[KitchenTallyScale alloc] initWithValue:[[ObjcScale alloc] init] visits:1] error:&error];
        CHECK(relayed != nil && relayed.visits == 2 && [relayed.value weigh:salt result:&weight error:&error] && weight == 10);
        NSData *bytes = [NSData dataWithBytes:"\x01\x02\x03" length:3];
        KitchenTallyDataRef *stamped = [kitchen stamp:[[KitchenTallyDataRef alloc] initWithValue:[PolyGlueData dataWithBytesOfData:bytes error:&error] visits:1] error:&error];
        CHECK(stamped != nil && stamped.visits == 2 && [[stamped.value bytesWithError:&error] isEqualToData:bytes]);

        id<KitchenTareScale> tareScale = [kitchen tareScaleWithError:&error];
        CHECK(tareScale != nil && [tareScale tareWithResult:&weight error:&error] && weight == 7);
        CHECK([kitchen tareOf:tareScale result:&weight error:&error] && weight == 7);
        CHECK([kitchen tareOf:[[ObjcTareScale alloc] init] result:&weight error:&error] && weight == 3);
        CHECK([kitchen tareOf:[[ObjcScale alloc] init] result:&weight error:&error] && weight == -1);
        id<PantryScale> reweighed = [kitchen reweigh:tareScale error:&error];
        CHECK([reweighed conformsToProtocol:@protocol(KitchenTareScale)]);
        id<KitchenTareScale> recast = (id<KitchenTareScale>)reweighed;
        CHECK([recast tareWithResult:&weight error:&error] && weight == 7);
        CHECK(![[kitchen reweigh:[[ObjcScale alloc] init] error:&error] conformsToProtocol:@protocol(KitchenTareScale)] && error == nil);
        CHECK([PolyGlueServiceRegistry set:@protocol(PantryScale) object:[[ObjcTareScale alloc] init] error:&error]);
        CHECK([kitchen tareOf:[PolyGlueServiceRegistry get:@protocol(PantryScale) error:&error] result:&weight error:&error] && weight == 3);
        CHECK([PolyGlueServiceRegistry clear:@protocol(PantryScale) error:&error]);
        PantryTimer *timer = [kitchen timerWithError:&error];
        CHECK([timer isKindOfClass:[KitchenOvenTimer class]]);
        KitchenOvenTimer *oven = (KitchenOvenTimer *)timer;
        CHECK(timer != nil && [timer secondsWithResult:&weight error:&error] && weight == 90);
        CHECK([oven degreesWithResult:&weight error:&error] && weight == 220 && [oven secondsWithResult:&weight error:&error] && weight == 90);
        printf("Objective-C linked modules passed\n");
    }

    return 0;
}
