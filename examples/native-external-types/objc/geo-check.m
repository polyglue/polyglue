#import <polyglue/objc/error.h>
#import <polyglue/objc/stream.h>
#import "geo-dress.h"
#import "geo-found.h"
#import "geo-leg.h"
#import "geo-location-service.h"
#import "geo-marker-board.h"
#import "geo-moved.h"
#import "geo-pin.h"
#import "geo-route-guide.h"
#import "geo-span-geo-point.h"
#import "geo-stop.h"
#include <stdio.h>
#include <stdlib.h>

#import "MAPDistance.h"
#import "MAPEastTracker.h"
#import "MAPGeoPoint.h"
#import "MAPLastMarkerPicker.h"
#import "MAPMarker.h"
#import "MAPTripOdometer.h"

static void require(BOOL condition, const char *message) {
    if (!condition) {
        fprintf(stderr, "The check failed: %s\n", message);
        abort();
    }
}

static void requireConversionFailure(NSError *error, const char *message) {
    require(error != nil && [error.domain isEqualToString:PolyGlueErrorDomain] && error.code == PolyGlueStatusConversionFailed, message);
}

static MAPGeoPoint *point(double latitude, double longitude) {
    return [[MAPGeoPoint alloc] initWithLatitude:latitude longitude:longitude];
}

static MAPDistance *distance(double meters) {
    return [[MAPDistance alloc] initWithMeters:meters];
}

// Reads a stream to its end and returns the values it delivered, with the error of a stream that failed.
static NSArray *valuesOf(PolyGlueStream *stream, NSError **error) {
    NSMutableArray *values = [NSMutableArray array];
    __block NSError *failure = nil;
    __block BOOL ended = NO;

    while (!ended) {
        dispatch_semaphore_t delivered = dispatch_semaphore_create(0);
        [stream nextWithCompletion:^(id _Nullable next, NSError *_Nullable reason) {
            if (next != nil) {
                [values addObject:(id)next];
            }

            failure = reason;
            ended = next == nil;
            dispatch_semaphore_signal(delivered);
        }];
        require(dispatch_semaphore_wait(delivered, dispatch_time(DISPATCH_TIME_NOW, 5 * (int64_t)NSEC_PER_SEC)) == 0, "the stream delivers");
    }

    *error = failure;
    return values;
}

typedef void (^MarkerCompletion)(MAPMarker *_Nullable result, NSError *_Nullable error);

// Waits for the marker an async operation delivers, with the error of one that failed.
static MAPMarker *markerOf(void (^start)(MarkerCompletion completion), NSError **error) {
    dispatch_semaphore_t delivered = dispatch_semaphore_create(0);
    __block MAPMarker *marker = nil;
    __block NSError *reason = nil;
    start(^(MAPMarker *result, NSError *failure) {
        marker = result;
        reason = failure;
        dispatch_semaphore_signal(delivered);
    });
    require(dispatch_semaphore_wait(delivered, dispatch_time(DISPATCH_TIME_NOW, 5 * (int64_t)NSEC_PER_SEC)) == 0, "the marker arrives");
    *error = reason;
    return marker;
}

// The app's types cross in lists, in a generic record, through a callback and in a stream.
static void checkRoutes(MAPGeoPoint *home, MAPGeoPoint *office) {
    NSError *error = nil;
    GeoRouteGuide *guide = [GeoRouteGuide createWithError:&error];
    GeoSpanGeoPoint *ends = [guide ends:@[ home, point(-23.0, -46.5), office ] error:&error];
    require([ends.start isEqual:home] && [ends.end isEqual:office], "the ends of a route");
    GeoSpanGeoPoint *reversed = [guide reversed:ends error:&error];
    require([reversed.start isEqual:office] && [reversed.end isEqual:home], "the ends the other way round");
    NSArray<MAPDistance *> *legs = @[ distance(700.0), distance(200.0) ];
    require([[guide legs:distance(900.0) last:200.0 error:&error] isEqualToArray:legs], "a distance split into legs");
    require([[guide total:@[ distance(300.0), distance(150.0) ] error:&error] isEqual:distance(450.0)], "the total of a list of distances");
    GeoMoved east = ^MAPGeoPoint *(MAPGeoPoint *from, MAPDistance *length, NSError **failure) {
        (void)failure;
        return point(from.latitude, from.longitude + length.meters / 100.0);
    };
    require([[guide walk:home moved:east error:&error] isEqual:point(-23.5, -43.5)], "a walk the Objective-C callback moved east");

    error = nil;
    require([guide reversed:[[GeoSpanGeoPoint alloc] initWithStart:home end:point(-95.0, 0.0)] error:&error] == nil, "a generic record that leaves the map");
    requireConversionFailure(error, "a generic record that leaves the map fails to convert");
    error = nil;
    require([guide legs:distance(900.0) last:1000.0 error:&error] == nil, "a list result with a negative distance");
    requireConversionFailure(error, "a list result with a negative distance fails to convert");
    error = nil;
    require([guide total:@[ distance(300.0), distance(-1.0) ] error:&error] == nil, "a negative distance in a list");
    requireConversionFailure(error, "a negative distance in a list fails to convert");
    error = nil;
    GeoMoved lost = ^MAPGeoPoint *(MAPGeoPoint *from, MAPDistance *length, NSError **failure) {
        (void)length;
        (void)failure;
        return point(from.latitude, 200.0);
    };
    require([guide walk:home moved:lost error:&error] == nil, "a callback result outside the map");
    requireConversionFailure(error, "a callback result outside the map fails to convert");

    NSArray<MAPGeoPoint *> *points = valuesOf([guide trail:home steps:20 error:&error], &error);
    require(error == nil && points.count == 20 && [points.lastObject isEqual:point(-3.5, -46.5)], "the points of a stream");
    (void)valuesOf([guide trail:point(88.0, 0.0) steps:5 error:&error], &error);
    requireConversionFailure(error, "a stream that leaves the map fails to convert");
}

// A marker stays the same live object of its owner, so a tap from any side reaches the code of the side that made it.
static void checkMarkers(MAPGeoPoint *home) {
    NSError *error = nil;
    GeoMarkerBoard *board = [GeoMarkerBoard createWithError:&error];
    __block int32_t taps = 0;
    int32_t (^count)(void) = ^int32_t {
        return ++taps;
    };
    MAPMarker *flag = [[MAPMarker alloc] initWithTitle:@"Flag" onTap:count];
    MAPMarker *placed = [board place:flag error:&error];
    require([placed.title isEqual:@"Flag"] && [placed tap] == 1 && taps == 1, "a tap through C++ reaches the Objective-C marker");

    MAPMarker *landmark = [board landmark:@"Tower" error:&error];
    MAPMarker *tower = [board place:landmark error:&error];
    require([tower.title isEqual:@"Tower"] && [tower tap] == 1, "a tap of a C++ marker");
    int32_t total = 0;
    require([board tapAll:@[ flag, tower ] result:&total error:&error] && total == 4, "a list of markers of both sides");
    MAPMarker *found = nil;
    require([board find:@"Tower" result:&found error:&error] && [found tap] == 3, "a found marker");
    require([board find:@"Bridge" result:&found error:&error] && found == nil, "no such marker");

    GeoPin *pin = [board pin:flag point:home error:&error];
    require([pin.marker.title isEqual:@"Flag"] && [pin.point isEqual:home], "a pinned marker");
    require([[board unpin:pin error:&error] tap] == 3, "a marker taken from its pin");

    MAPMarker *last = markerOf(^(MarkerCompletion completion) {
        [board lastWithCompletion:completion];
    }, &error);
    require([last.title isEqual:@"Tower"], "the last marker from an async call");
    NSArray<MAPMarker *> *toured = valuesOf([board tourWithError:&error], &error);
    require([[toured valueForKey:@"title"] isEqual:@[ @"Flag", @"Tower" ]], "the markers of a stream");
    MAPLastMarkerPicker *picker = [[MAPLastMarkerPicker alloc] init];
    require([[board pickWith:picker error:&error] tap] == 4, "the marker the Objective-C picker chose");
    GeoDress big = ^MAPMarker *(MAPMarker *marker, NSError **failure) {
        (void)failure;
        int32_t (^onTap)(void) = ^int32_t {
            return [marker tap];
        };
        return [[MAPMarker alloc] initWithTitle:[@"Big " stringByAppendingString:marker.title] onTap:onTap];
    };
    MAPMarker *dressed = [board dress:big error:&error];
    require([dressed.title isEqual:@"Big Tower"] && [dressed tap] == 5, "the marker an Objective-C callback dressed");
    MAPMarker *bridge = markerOf(^(MarkerCompletion completion) {
        [board order:picker title:@"Bridge" completion:completion];
    }, &error);
    require([bridge tap] == 1, "a marker the Objective-C picker made");

    MAPMarker *untitled = [[MAPMarker alloc] initWithTitle:@"" onTap:count];
    error = nil;
    require([board place:untitled error:&error] == nil, "an argument without a title");
    requireConversionFailure(error, "an argument without a title fails to convert");
    error = nil;
    require([board landmark:@"" error:&error] == nil, "a result without a title");
    requireConversionFailure(error, "a result without a title fails to convert");
    error = nil;
    require(![board tapAll:@[ flag, untitled ] result:&total error:&error], "a list element without a title");
    requireConversionFailure(error, "a list element without a title fails to convert");
    error = nil;
    MAPMarker *refused = markerOf(^(MarkerCompletion completion) {
        [board order:picker title:@"" completion:completion];
    }, &error);
    require(refused == nil, "a picker result without a title");
    requireConversionFailure(error, "a picker result without a title fails to convert");
    require([board clearWithError:&error] && taps == 3, "a refused call taps nothing");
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
        checkRoutes(point(-23.5, -46.5), point(-22.5, -46.5));
        checkMarkers(point(-23.5, -46.5));
        printf("Objective-C external types passed\n");
    }

    return 0;
}
