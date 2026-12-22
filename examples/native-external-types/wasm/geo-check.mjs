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
  console.log("JavaScript external types passed");
}
