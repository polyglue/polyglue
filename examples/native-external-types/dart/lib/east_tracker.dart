import 'package:geo/geo.dart';
import 'package:maps/geo_point.dart';

// Moves each point it receives east by the given degrees, so a large step leaves the map and its result fails to convert.
final class EastTracker implements Tracker {
  const EastTracker(this.degrees);

  final double degrees;

  @override
  GeoPoint report(GeoPoint point) => GeoPoint(point.latitude, point.longitude + degrees);
}
