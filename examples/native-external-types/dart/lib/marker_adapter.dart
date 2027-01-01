import 'package:geo/geo.dart';

import 'app_marker_handle.dart';
import 'marker.dart';

/// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
final class MarkerAdapter {
  const MarkerAdapter._();

  static MarkerHandle toRepresentation(Marker value) {
    validated(value.title);
    return AppMarkerHandle(value);
  }

  static Marker fromRepresentation(MarkerHandle value) => Marker(validated(value.title()), value.tap);

  static String validated(String title) {
    if (title.isEmpty) {
      throw ArgumentError('The marker has no title');
    }

    return title;
  }
}
