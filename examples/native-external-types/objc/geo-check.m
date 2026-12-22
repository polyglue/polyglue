#include <stdio.h>
#include <stdlib.h>

#import "MAPDistance.h"
#import "MAPEastTracker.h"
#import "MAPGeoPoint.h"
#import "MAPTripOdometer.h"
#import "geo-objc.h"

static void require(BOOL condition, const char *message) {
    if (!condition) {
        fprintf(stderr, "The check failed: %s\n", message);
        abort();
    }
}

static void requireConversionFailure(NSError *error, const char *message) {
    require(error != nil && [error.domain isEqualToString:PolyGlueObjcErrorDomain] && error.code == PolyGlueStatusConversionFailed, message);
}

static MAPGeoPoint *point(double latitude, double longitude) {
    return [[MAPGeoPoint alloc] initWithLatitude:latitude longitude:longitude];
}

static MAPDistance *distance(double meters) {
    return [[MAPDistance alloc] initWithMeters:meters];
}

// Objective-C calls the C++ location service with the app's own MAPGeoPoint, which each side converts through its adapter, and lets C++ call an Objective-C tracker the same way.
int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        GeoLocationService *service = [GeoLocationService createWithError:&error];
        require(service != nil, "the service");
        require([[service currentWithError:&error] isEqual:point(-23.5, -46.6)], "the current point");
        MAPGeoPoint *north = point(-22.5, -46.6);
        require([[service move:point(-23.5, -46.6) meters:111000.0 error:&error] isEqual:north], "a point moved one degree north");

        dispatch_semaphore_t finished = dispatch_semaphore_create(0);
        __block MAPGeoPoint *last = nil;
        [service lastWithCompletion:^(MAPGeoPoint *_Nullable result, NSError *_Nullable failure) {
            (void)failure;
            last = result;
            dispatch_semaphore_signal(finished);
        }];
        require(dispatch_semaphore_wait(finished, dispatch_time(DISPATCH_TIME_NOW, 5 * (int64_t)NSEC_PER_SEC)) == 0, "the async call completes");
        require([last isEqual:north], "the last point from an async call");

        GeoStop *office = [service stop:@"Office" error:&error];
        require([office.name isEqualToString:@"Office"] && [office.point isEqual:north], "a stop holding the current point");
        GeoFound *place = [service visit:[[GeoStop alloc] initWithName:@"Beach" point:point(-10.0, 1.0)] error:&error];
        require(place.tag == GeoFoundTagPlace && [place.place isEqual:point(-10.0, 1.0)], "a stop in the south is a place");
        GeoFound *nothing = [service visit:[[GeoStop alloc] initWithName:@"Harbor" point:point(10.0, 1.0)] error:&error];
        require(nothing.tag == GeoFoundTagNothing, "a stop in the north finds nothing");

        MAPGeoPoint *nearest = nil;
        require([service nearest:@[ point(12.0, 1.0), point(-12.0, 2.0) ] result:&nearest error:&error] && [nearest isEqual:point(-12.0, 2.0)], "the first southern point of a list");
        require([service nearest:@[ point(12.0, 1.0) ] result:&nearest error:&error] && nearest == nil, "no southern point");

        // C++ calls the Objective-C tracker, which receives and returns the app's MAPGeoPoint.
        MAPEastTracker *east = [[MAPEastTracker alloc] initWithDegrees:1.5];
        require([[service follow:east point:point(-5.0, 10.0) error:&error] isEqual:point(-5.0, 11.5)], "a point the Objective-C tracker moved east");

        // The adapter rejects an argument outside the map before the call, the C++ adapter rejects a result outside the map, and a tracker that leaves the map fails the call.
        error = nil;
        require([service move:point(-95.0, 0.0) meters:1.0 error:&error] == nil, "an argument outside the map");
        requireConversionFailure(error, "an argument outside the map fails to convert");
        error = nil;
        require([service move:point(89.5, 0.0) meters:222000.0 error:&error] == nil, "a result outside the map");
        requireConversionFailure(error, "a result outside the map fails to convert");
        error = nil;
        require([service follow:[[MAPEastTracker alloc] initWithDegrees:200.0] point:point(0.0, 0.0) error:&error] == nil, "a tracker result outside the map");
        requireConversionFailure(error, "a tracker result outside the map fails to convert");
        error = nil;
        require(![service nearest:@[ point(-12.0, 2.0), point(0.0, 190.0) ] result:&nearest error:&error], "a list element outside the map");
        requireConversionFailure(error, "a list element outside the map fails to convert");

        // A MAPDistance crosses as a plain float64, directly, in a record, as an optional value and through an odometer that C++ calls.
        GeoLeg *leg = [service leg:distance(1000.0) detour:distance(250.0) error:&error];
        require([leg.length isEqual:distance(1000.0)] && [leg.detour isEqual:distance(250.0)], "a leg holding two distances");
        require([leg isEqual:[[GeoLeg alloc] initWithLength:distance(1000.0) detour:distance(250.0)]], "equal legs");
        require([service leg:distance(1000.0) detour:nil error:&error].detour == nil, "a leg with no detour");
        require([[service remaining:leg walked:distance(400.0) error:&error] isEqual:distance(850.0)], "the distance left");
        require([[service measure:[[MAPTripOdometer alloc] initWithMeters:100.0] walked:distance(50.0) error:&error] isEqual:distance(150.0)], "a distance the Objective-C odometer added");
        require([[service walkedWithError:&error] isEqual:distance(150.0)], "the distance walked");
        error = nil;
        require([service remaining:leg walked:distance(-1.0) error:&error] == nil, "a negative argument");
        requireConversionFailure(error, "a negative argument fails to convert");
        error = nil;
        require([service remaining:leg walked:distance(2000.0) error:&error] == nil, "a negative result");
        requireConversionFailure(error, "a negative result fails to convert");
        error = nil;
        require([service measure:[[MAPTripOdometer alloc] initWithMeters:-100.0] walked:distance(50.0) error:&error] == nil, "a negative odometer result");
        requireConversionFailure(error, "a negative odometer result fails to convert");
        printf("Objective-C external types passed\n");
    }

    return 0;
}
