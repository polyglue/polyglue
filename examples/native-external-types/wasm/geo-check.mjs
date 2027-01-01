import { EastTracker } from "./east-tracker.mjs";
import { TripOdometer } from "./trip-odometer.mjs";

function check(result, description) {
    if (!result) {
        throw new Error(`The check failed: ${description}`);
    }
}

function checkConversionFailure(api, action, description) {
    try {
        action();
    } catch (error) {
        check(error instanceof api.PolyGlueError && error.status === api.PolyGlueStatus.ConversionFailed, `${description}: received ${error}`);
        return;
    }

    throw new Error(`The check failed: ${description}`);
}

// JavaScript calls the C++ location service with the app's own GeoPoint, which each side converts through its adapter, and lets C++ call a JavaScript tracker the same way.
export async function verifyInterop(api) {
    const service = api.LocationService.create();
    const start = service.current();
    // The app's module sits next to the bundle, so the check takes its class from the first point the service returns.
    const GeoPoint = start.constructor;
    const point = (latitude, longitude) => new GeoPoint(latitude, longitude);
    const same = (actual, latitude, longitude) => actual instanceof GeoPoint && actual.equals(point(latitude, longitude));

    check(GeoPoint.name === "GeoPoint" && !(start instanceof api.GeoPointValue) && same(start, -23.5, -46.6), "the current point is the app's GeoPoint");
    check(same(service.move(start, 111000), -22.5, -46.6), "a point moved one degree north");
    check(same(await service.last(), -22.5, -46.6), "the last point from an async call");

    const office = service.stop("Office");
    check(office.name === "Office" && same(office.point, -22.5, -46.6), "a stop holding the current point");
    const place = service.visit(new api.Stop("Beach", point(-10, 1)));
    check(place.tag === "Place" && same(place.value, -10, 1), "a stop in the south is a place");
    check(service.visit(new api.Stop("Harbor", point(10, 1))).tag === "Nothing", "a stop in the north finds nothing");
    check(same(service.nearest([point(12, 1), point(-12, 2)]), -12, 2), "the first southern point of a list");
    check(service.nearest([point(12, 1)]) === null, "no southern point");

    // C++ calls the JavaScript tracker, which receives and returns the app's GeoPoint.
    check(same(service.follow(new EastTracker(GeoPoint, 1.5), point(-5, 10)), -5, 11.5), "a point the JavaScript tracker moved east");

    // The adapter rejects an argument outside the map before the call, the C++ adapter rejects a result outside the map, and a tracker that leaves the map fails the call.
    checkConversionFailure(api, () => service.move(point(-95, 0), 1), "an argument outside the map");
    checkConversionFailure(api, () => service.move({ latitude: 1, longitude: 1 }, 1), "an argument that is not a GeoPoint");
    checkConversionFailure(api, () => service.move(point(89.5, 0), 222000), "a result outside the map");
    checkConversionFailure(api, () => service.follow(new EastTracker(GeoPoint, 200), point(0, 0)), "a tracker result outside the map");
    checkConversionFailure(api, () => service.nearest([point(-12, 2), point(0, 190)]), "a list element outside the map");

    // A Distance crosses as a plain float64, directly, in a record, as an optional value and through an odometer that C++ calls.
    const Distance = service.walked().constructor;
    const distance = (meters) => new Distance(meters);
    const sameDistance = (actual, meters) => actual instanceof Distance && actual.equals(distance(meters));

    check(Distance.name === "Distance" && sameDistance(service.walked(), 0), "nothing walked yet");
    const leg = service.leg(distance(1000), distance(250));
    check(sameDistance(leg.length, 1000) && sameDistance(leg.detour, 250), "a leg holding two distances");
    check(service.leg(distance(1000), null).detour === null, "a leg with no detour");
    check(sameDistance(service.remaining(leg, distance(400)), 850), "the distance left");
    check(sameDistance(service.measure(new TripOdometer(Distance, 100), distance(50)), 150), "a distance the JavaScript odometer added");
    check(sameDistance(service.walked(), 150), "the distance walked");
    checkConversionFailure(api, () => service.remaining(leg, distance(-1)), "a negative argument");
    checkConversionFailure(api, () => service.remaining(leg, 400), "an argument that is not a Distance");
    checkConversionFailure(api, () => service.remaining(leg, distance(2000)), "a negative result");
    checkConversionFailure(api, () => service.measure(new TripOdometer(Distance, -100), distance(50)), "a negative odometer result");

    // The app's types cross in lists, in a generic record, through a callback and in a stream.
    const guide = api.RouteGuide.create();
    const home = point(-23.5, -46.5);
    const ends = guide.ends([home, point(-23, -46.5), point(-22.5, -46.5)]);
    check(ends instanceof api.SpanGeoPoint && same(ends.start, -23.5, -46.5) && same(ends.end, -22.5, -46.5), "the ends of a route");
    const reversed = guide.reversed(ends);
    check(same(reversed.start, -22.5, -46.5) && same(reversed.end, -23.5, -46.5), "the ends the other way round");
    const legs = guide.legs(distance(900), 200);
    check(legs.length === 2 && sameDistance(legs[0], 700) && sameDistance(legs[1], 200), "a distance split into legs");
    check(sameDistance(guide.total([distance(300), distance(150)]), 450), "the total of a list of distances");
    const walked = guide.walk(home, (from, length) => point(from.latitude, from.longitude + length.meters / 100));
    check(same(walked, -23.5, -43.5), "a walk the JavaScript callback moved east");
    checkConversionFailure(api, () => guide.reversed(new api.SpanGeoPoint(home, point(-95, 0))), "a generic record that leaves the map");
    checkConversionFailure(api, () => guide.legs(distance(900), 1000), "a list result with a negative distance");
    checkConversionFailure(api, () => guide.total([distance(300), distance(-1)]), "a negative distance in a list");
    checkConversionFailure(api, () => guide.walk(home, (from) => point(from.latitude, 200)), "a callback result outside the map");

    let steps = 0;

    for await (const reached of guide.trail(home, 20)) {
        steps += 1;
        check(same(reached, -23.5 + steps, -46.5), "a point of a stream");
    }

    check(steps === 20, "every point of a stream");
    let ended = null;

    try {
        for await (const reached of guide.trail(point(88, 0), 5)) {
            check(reached.latitude <= 90, "a point on the map");
        }
    } catch (error) {
        ended = error;
    }

    check(ended instanceof api.PolyGlueError && ended.status === api.PolyGlueStatus.ConversionFailed, `a stream that leaves the map: received ${ended}`);

    // A marker stays the same live object of its owner, so a tap from any side reaches the code of the side that made it.
    const board = api.MarkerBoard.create();
    const tower = board.place(board.landmark("Tower"));
    const Marker = tower.constructor;
    let taps = 0;
    const flag = new Marker("Flag", () => (taps += 1));
    const placed = board.place(flag);
    check(placed instanceof Marker && placed.title === "Flag" && placed.tap() === 1 && taps === 1, "a tap through C++ reaches the JavaScript marker");
    check(tower.title === "Tower" && tower.tap() === 1, "a tap of a C++ marker");
    check(board.tapAll([flag, tower]) === 4, "a list of markers of both sides");
    check(board.find("Tower").tap() === 3 && board.find("Bridge") === null, "a found marker");
    const pin = board.pin(flag, home);
    check(pin.marker.title === "Flag" && same(pin.point, -23.5, -46.5), "a pinned marker");
    check(board.unpin(pin).tap() === 3, "a marker taken from its pin");
    check((await board.last()).title === "Flag", "the last marker from an async call");
    const titles = [];

    for await (const marker of board.tour()) {
        titles.push(marker.title);
    }

    check(titles.join() === "Tower,Flag", "the markers of a stream");
    const picker = { pick: (markers) => markers[0], create: async (title) => new Marker(title, () => 1) };
    check(board.pickWith(picker).tap() === 4, "the marker the JavaScript picker chose");
    const dressed = board.dress((marker) => new Marker(`Big ${marker.title}`, () => marker.tap()));
    check(dressed.title === "Big Flag" && dressed.tap() === 4, "the marker a JavaScript callback dressed");
    check((await board.order(picker, "Bridge")).tap() === 1, "a marker the JavaScript picker made");
    checkConversionFailure(api, () => board.place(new Marker("", () => 0)), "an argument without a title");
    checkConversionFailure(api, () => board.place({ title: "Flag" }), "an argument that is not a Marker");
    checkConversionFailure(api, () => board.landmark(""), "a result without a title");
    checkConversionFailure(api, () => board.tapAll([flag, new Marker("", () => 0)]), "a list element without a title");
    board.clear();
    check(taps === 4, "a refused call taps nothing");
    console.log("JavaScript external types passed");
}
