import 'package:geo/geo.dart';

import 'geo_point.dart';

export 'dart_compass.dart';

/// Converts between the app's GeoPoint and the GeoPointValue that crosses languages, and rejects a point outside the map in both directions.
final class GeoPointAdapter {
  const GeoPointAdapter._();

  static GeoPointValue toRepresentation(GeoPoint value) {
    check(value.latitude, value.longitude);
    return GeoPointValue(value.latitude, value.longitude);
  }

  static GeoPoint fromRepresentation(GeoPointValue value) {
    check(value.latitude, value.longitude);
    return GeoPoint(value.latitude, value.longitude);
  }

  static void check(double latitude, double longitude) {
    if (!latitude.isFinite || latitude < -90.0 || latitude > 90.0 || !longitude.isFinite || longitude < -180.0 || longitude > 180.0) {
      throw ArgumentError('The point is outside the map');
    }
  }
}
