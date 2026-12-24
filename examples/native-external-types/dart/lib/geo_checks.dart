import 'package:geo/geo.dart';
import 'package:maps/dart_compass.dart';
import 'package:maps/distance.dart';
import 'package:maps/east_tracker.dart';
import 'package:maps/geo_point.dart';
import 'package:maps/trip_odometer.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError('The check failed: $message');
  }
}

void checkConversionFailure(void Function() call, String message) {
  try {
    call();
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.conversionFailed, '$message: ${error.status}');
    return;
  }

  throw StateError('The check failed: $message');
}

// Dart calls the C++ location service with the app's own GeoPoint, which each side converts through its adapter, and lets C++ call a Dart tracker the same way.
Future<void> verifyGeo() async {
  check(DartCompass.created == 0 && TripPlanner.heading() == 'Heading 1', 'C++ reads the compass first, which creates the class the IDL names');
  check(ServiceRegistry.get<Compass>().heading() == 'Heading 1' && DartCompass.created == 1, 'Dart reaches the same compass');

  final service = LocationService.create();
  check(service.current() == const GeoPoint(-23.5, -46.6), 'the current point');
  const north = GeoPoint(-22.5, -46.6);
  check(service.move(const GeoPoint(-23.5, -46.6), 111000.0) == north, 'a point moved one degree north');
  check(await service.last() == north, 'the last point from an async call');

  final office = service.stop('Office');
  check(office.name == 'Office' && office.point == north, 'a stop holding the current point');
  final place = service.visit(Stop('Beach', const GeoPoint(-10.0, 1.0)));
  check(place is FoundPlace && place.value == const GeoPoint(-10.0, 1.0), 'a stop in the south is a place');
  check(service.visit(Stop('Harbor', const GeoPoint(10.0, 1.0))) is FoundNothing, 'a stop in the north finds nothing');

  const south = GeoPoint(-12.0, 2.0);
  check(service.nearest([const GeoPoint(12.0, 1.0), south]) == south, 'the first southern point of a list');
  check(service.nearest([const GeoPoint(12.0, 1.0)]) == null, 'no southern point');

  // C++ calls the Dart tracker, which receives and returns the app's GeoPoint.
  check(service.follow(const EastTracker(1.5), const GeoPoint(-5.0, 10.0)) == const GeoPoint(-5.0, 11.5), 'a point the Dart tracker moved east');

  // The adapter rejects an argument outside the map before the call, the C++ adapter rejects a result outside the map, and a tracker that leaves the map fails the call.
  checkConversionFailure(() => service.move(const GeoPoint(-95.0, 0.0), 1.0), 'an argument outside the map');
  checkConversionFailure(() => service.move(const GeoPoint(89.5, 0.0), 222000.0), 'a result outside the map');
  checkConversionFailure(() => service.follow(const EastTracker(200.0), const GeoPoint(0.0, 0.0)), 'a tracker result outside the map');
  checkConversionFailure(() => service.nearest([south, const GeoPoint(0.0, 190.0)]), 'a list element outside the map');

  // A Distance crosses as a plain float64, directly, in a record, as an optional value and through an odometer that C++ calls.
  final leg = service.leg(const Distance(1000.0), const Distance(250.0));
  check(leg == Leg(const Distance(1000.0), detour: const Distance(250.0)), 'a leg holding two distances');
  check(service.leg(const Distance(1000.0), null).detour == null, 'a leg with no detour');
  check(service.remaining(leg, const Distance(400.0)) == const Distance(850.0), 'the distance left');
  check(service.measure(TripOdometer(100.0), const Distance(50.0)) == const Distance(150.0), 'a distance the Dart odometer added');
  check(service.walked() == const Distance(150.0), 'the distance walked');
  checkConversionFailure(() => service.remaining(leg, const Distance(-1.0)), 'a negative argument');
  checkConversionFailure(() => service.remaining(leg, const Distance(2000.0)), 'a negative result');
  checkConversionFailure(() => service.measure(TripOdometer(-100.0), const Distance(50.0)), 'a negative odometer result');
}
