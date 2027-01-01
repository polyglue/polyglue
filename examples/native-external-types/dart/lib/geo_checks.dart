import 'package:geo/geo.dart';
import 'package:maps/dart_compass.dart';
import 'package:maps/distance.dart';
import 'package:maps/east_tracker.dart';
import 'package:maps/first_marker_picker.dart';
import 'package:maps/geo_point.dart';
import 'package:maps/marker.dart';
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
  check(ServiceRegistry.get(compassService).heading() == 'Heading 1' && DartCompass.created == 1, 'Dart reaches the same compass');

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
  await checkRoutes(const GeoPoint(-23.5, -46.5), const GeoPoint(-22.5, -46.5));
  await checkMarkers(const GeoPoint(-23.5, -46.5));
}

// The app's types cross in lists, in a generic record, through a callback and in a stream.
Future<void> checkRoutes(GeoPoint home, GeoPoint office) async {
  final guide = RouteGuide.create();
  final ends = guide.ends([home, const GeoPoint(-23.0, -46.5), office]);
  check(ends.start == home && ends.end == office, 'the ends of a route');
  final reversed = guide.reversed(ends);
  check(reversed.start == office && reversed.end == home, 'the ends the other way round');
  final legs = guide.legs(const Distance(900.0), 200.0);
  check(legs.length == 2 && legs[0] == const Distance(700.0) && legs[1] == const Distance(200.0), 'a distance split into legs');
  check(guide.total(const [Distance(300.0), Distance(150.0)]) == const Distance(450.0), 'the total of a list of distances');
  final walked = guide.walk(home, (point, walked) => GeoPoint(point.latitude, point.longitude + walked.meters / 100.0));
  check(walked == const GeoPoint(-23.5, -43.5), 'a walk the Dart callback moved east');
  checkConversionFailure(() => guide.reversed(SpanGeoPoint(home, const GeoPoint(-95.0, 0.0))), 'a generic record that leaves the map');
  checkConversionFailure(() => guide.legs(const Distance(900.0), 1000.0), 'a list result with a negative distance');
  checkConversionFailure(() => guide.total(const [Distance(300.0), Distance(-1.0)]), 'a negative distance in a list');
  checkConversionFailure(() => guide.walk(home, (point, walked) => GeoPoint(point.latitude, 200.0)), 'a callback result outside the map');

  final points = await guide.trail(home, 20).toList();
  check(points.length == 20 && points.last == const GeoPoint(-3.5, -46.5), 'the points of a stream');

  try {
    await guide.trail(const GeoPoint(88.0, 0.0), 5).drain<void>();
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.conversionFailed, 'a stream that leaves the map: ${error.status}');
    return;
  }

  throw StateError('The check failed: a stream that leaves the map');
}

// A marker stays the same live object of its owner, so a tap from any side reaches the code of the side that made it.
Future<void> checkMarkers(GeoPoint home) async {
  final board = MarkerBoard.create();
  var taps = 0;
  final flag = Marker('Flag', () => ++taps);
  final placed = board.place(flag);
  check(placed.title == 'Flag' && placed.tap() == 1 && taps == 1, 'a tap through C++ reaches the Dart marker');

  final tower = board.place(board.landmark('Tower'));
  check(tower.title == 'Tower' && tower.tap() == 1, 'a tap of a C++ marker');
  check(board.tapAll([flag, tower]) == 4, 'a list of markers of both sides');
  check(board.find('Tower')?.tap() == 3 && board.find('Bridge') == null, 'a found marker');

  final pin = board.pin(flag, home);
  check(pin.marker.title == 'Flag' && pin.point == home, 'a pinned marker');
  check(board.unpin(pin).tap() == 3, 'a marker taken from its pin');
  check((await board.last()).title == 'Tower', 'the last marker from an async call');
  final titles = [await for (final marker in board.tour()) marker.title];
  check(titles.join(', ') == 'Flag, Tower', 'the markers of a stream');
  check(board.pickWith(const FirstMarkerPicker()).tap() == 4, 'the marker the Dart picker chose');
  final dressed = board.dress((marker) => Marker('Big ${marker.title}', marker.tap));
  check(dressed.title == 'Big Tower' && dressed.tap() == 4, 'the marker a Dart callback dressed');
  check((await board.order(const FirstMarkerPicker(), 'Bridge')).tap() == 1, 'a marker the Dart picker made');

  checkConversionFailure(() => board.place(Marker('', () => 0)), 'an argument without a title');
  checkConversionFailure(() => board.landmark(''), 'a result without a title');
  checkConversionFailure(() => board.tapAll([flag, Marker('', () => 0)]), 'a list element without a title');
  board.clear();
  check(taps == 4, 'a refused call taps nothing');
}
