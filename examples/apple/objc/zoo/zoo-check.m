#import <polyglue/objc/service-registry.h>
#import "zoo-animal.h"
#import "zoo-aviary.h"
#import "zoo-dog.h"
#import "zoo-feeder.h"
#import "zoo-keeper.h"
#import "zoo-night-feeder.h"
#import "zoo-resident.h"
#import "zoo-shape.h"
#import "zoo-square.h"
#import "objc-aviary.h"
#import "objc-dog.h"
#import "objc-night-feeder.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

// An Objective-C dog crosses as an animal, and C++ casts it back to a dog through the same provider.
static void checkObjcDog(ZooKeeper *keeper) {
    NSError *error = nil;
    ObjcDog *dog = [[ObjcDog alloc] initWithName:@"Rex"];
    NSString *described = [keeper describe:dog error:&error];
    CHECK(error == nil && [described isEqualToString:@"Rex has 4 legs arfarf"]);
    CHECK([[keeper title:dog error:&error] isEqualToString:@"Sir Rex"] && error == nil);

    id<ZooResident> resident = [keeper adopt:dog error:&error];
    CHECK(error == nil && resident != nil);
    CHECK([[resident nameWithError:&error] isEqualToString:@"Rex"]);

    CHECK([resident conformsToProtocol:@protocol(ZooDog)]);
    id<ZooDog> again = (id<ZooDog>)resident;
    CHECK(error == nil && again != nil);
    CHECK([[again bark:1 error:&error] isEqualToString:@"arf"]);

    CHECK([dog conformsToProtocol:@protocol(ZooDog)]);
    id<ZooDog> same = (id<ZooDog>)dog;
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

    CHECK([animal conformsToProtocol:@protocol(ZooDog)]);
    id<ZooDog> dog = (id<ZooDog>)animal;
    CHECK(error == nil && dog != nil);
    CHECK([[dog bark:2 error:&error] isEqualToString:@"woofwoof"]);
    CHECK([[dog formalName:YES error:&error] isEqualToString:@"Sir Fido"] && [[dog nameWithError:&error] isEqualToString:@"Fido"]);
    CHECK([[keeper describe:dog error:&error] isEqualToString:@"Fido has 4 legs woofwoof"]);

    id<ZooAnimal> cat = [keeper cat:@"Tom" error:&error];
    CHECK(cat != nil && error == nil);
    CHECK(![cat conformsToProtocol:@protocol(ZooDog)]);
    CHECK([[keeper describe:cat error:&error] isEqualToString:@"Tom has 4 legs"]);
}

// A call-only square subclasses the call-only shape, so it passes where a shape is expected and is cast back.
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
    CHECK([widest isKindOfClass:[ZooSquare class]]);
    ZooSquare *cast = (ZooSquare *)widest;
    double side = 0;
    CHECK([cast sideWithResult:&side error:&error] && side == 3);
}

// Each completion arrives on another queue, so the check waits for it with a semaphore.
static void await(void (^start)(dispatch_semaphore_t done)) {
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    start(done);
    CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
}

// Interfaces with async operations inherit: a derived reference runs the async operations it inherits, and a derived implementation keeps its view when it crosses or is stored as a base.
static void checkFeeders(ZooKeeper *keeper) {
    NSError *error = nil;
    id<ZooNightFeeder> cppFeeder = [keeper nightFeederWithError:&error];
    CHECK(error == nil && cppFeeder != nil);
    await(^(dispatch_semaphore_t done) {
        [cppFeeder feed:5 completion:^(int32_t result, NSError *completionError) {
            CHECK(completionError == nil && result == 10);
            dispatch_semaphore_signal(done);
        }];
    });
    await(^(dispatch_semaphore_t done) {
        [cppFeeder lampWithCompletion:^(NSString *result, NSError *completionError) {
            CHECK(completionError == nil && [result isEqualToString:@"on"]);
            dispatch_semaphore_signal(done);
        }];
    });
    int32_t shift = 0;
    CHECK([cppFeeder shiftWithResult:&shift error:&error] && shift == 3);

    BOOL night = NO;
    CHECK([keeper isNightFeeder:[[ObjcNightFeeder alloc] init] result:&night error:&error] && night);

    CHECK([PolyGlueServiceRegistry set:@protocol(ZooFeeder) object:[[ObjcNightFeeder alloc] init] error:&error]);
    id<ZooFeeder> stored = [PolyGlueServiceRegistry get:@protocol(ZooFeeder) error:&error];
    CHECK(error == nil && stored != nil);
    await(^(dispatch_semaphore_t done) {
        [stored feed:4 completion:^(int32_t result, NSError *completionError) {
            CHECK(completionError == nil && result == 12);
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK([stored conformsToProtocol:@protocol(ZooNightFeeder)]);
    id<ZooNightFeeder> storedNight = (id<ZooNightFeeder>)stored;
    CHECK(error == nil && storedNight != nil);
    await(^(dispatch_semaphore_t done) {
        [storedNight lampWithCompletion:^(NSString *result, NSError *completionError) {
            CHECK(completionError == nil && [result isEqualToString:@"lit"]);
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK([PolyGlueServiceRegistry clear:@protocol(ZooFeeder) error:&error]);

    BOOL aviary = NO;
    CHECK([keeper isAviary:[[ObjcAviary alloc] init] result:&aviary error:&error] && aviary);
    CHECK([PolyGlueServiceRegistry set:@protocol(ZooResident) object:[[ObjcAviary alloc] init] error:&error]);
    id<ZooAviary> storedAviary = [PolyGlueServiceRegistry get:@protocol(ZooResident) error:&error];
    CHECK(error == nil && storedAviary != nil);
    await(^(dispatch_semaphore_t done) {
        [storedAviary singWithCompletion:^(NSString *result, NSError *completionError) {
            CHECK(completionError == nil && [result isEqualToString:@"tweet"]);
            dispatch_semaphore_signal(done);
        }];
    });
    CHECK([PolyGlueServiceRegistry clear:@protocol(ZooResident) error:&error]);
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        ZooKeeper *keeper = [ZooKeeper createWithError:&error];
        CHECK(error == nil && keeper != nil);
        checkObjcDog(keeper);
        checkCppAnimals(keeper);
        checkShapes(keeper);
        checkFeeders(keeper);
        printf("Objective-C inheritance passed\n");
    }

    return EXIT_SUCCESS;
}
