import 'package:geo/geo.dart';

import 'marker.dart';

/// Lets other languages reach a marker of the app.
final class AppMarkerHandle implements MarkerHandle {
  const AppMarkerHandle(this.marker);

  final Marker marker;

  @override
  String title() => marker.title;

  @override
  int tap() => marker.tap();
}
