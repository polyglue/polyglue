#import "objc-dog.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

// An Objective-C dog crosses as an animal, and C++ casts it back to a dog through the same provider.
static void checkObjcDog(ZooKeeper *keeper) {
    NSError *error = nil;
    ObjcDog *dog = [[ObjcDog alloc] initWithName:@"Rex"];
    NSString *described = [keeper describe:dog error:&error];
    CHECK(error == nil && [described isEqualToString:@"Rex has 4 legs arfarf"]);

    id<ZooResident> resident = [keeper adopt:dog error:&error];
    CHECK(error == nil && resident != nil);
    CHECK([[resident nameWithError:&error] isEqualToString:@"Rex"]);

    id<ZooDog> again = [ZooDogService cast:resident error:&error];
    CHECK(error == nil && again != nil);
    CHECK([[again bark:1 error:&error] isEqualToString:@"arf"]);

    id<ZooDog> same = [ZooDogService cast:dog error:&error];
    CHECK(same == dog && error == nil);
}

// A C++ dog arrives as an animal proxy, reaches inherited operations and casts to a dog. A C++ cat does not.
static void checkCppAnimals(ZooKeeper *keeper) {
    NSError *error = nil;
    id<ZooAnimal> animal = [keeper dog:@"Fido" error:&error];
    CHECK(error == nil && animal != nil);
    CHECK([[animal nameWithError:&error] isEqualToString:@"Fido"]);
    int32_t legs = 0;
    CHECK([animal legsWithResult:&legs error:&error] && legs == 4);

    id<ZooDog> dog = [ZooDogService cast:animal error:&error];
    CHECK(error == nil && dog != nil);
    CHECK([[dog bark:2 error:&error] isEqualToString:@"woofwoof"]);
    CHECK([[keeper describe:dog error:&error] isEqualToString:@"Fido has 4 legs woofwoof"]);

    id<ZooAnimal> cat = [keeper cat:@"Tom" error:&error];
    CHECK(cat != nil && error == nil);
    CHECK([ZooDogService cast:cat error:&error] == nil && error == nil);
    CHECK([[keeper describe:cat error:&error] isEqualToString:@"Tom has 4 legs"]);
}

// A call-only square subclasses the call-only shape, so it passes where a shape is expected and casts back.
static void checkShapes(ZooKeeper *keeper) {
    NSError *error = nil;
    ZooSquare *square = [ZooSquare create:2 error:&error];
    CHECK(error == nil && [square isKindOfClass:[ZooShape class]]);
    double area = 0;
    CHECK([square areaWithResult:&area error:&error] && area == 4);
    double measured = 0;
    CHECK([keeper measure:square result:&measured error:&error] && measured == 6);

    ZooShape *widest = [keeper widestWithError:&error];
    CHECK(error == nil && widest != nil);
    ZooSquare *cast = [ZooSquare cast:widest error:&error];
    double side = 0;
    CHECK(cast != nil && [cast sideWithResult:&side error:&error] && side == 3);
    CHECK([ZooSquare cast:square error:&error] == square);
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        ZooKeeper *keeper = [ZooKeeper createWithError:&error];
        CHECK(error == nil && keeper != nil);
        checkObjcDog(keeper);
        checkCppAnimals(keeper);
        checkShapes(keeper);
        printf("Objective-C inheritance passed\n");
    }

    return EXIT_SUCCESS;
}
