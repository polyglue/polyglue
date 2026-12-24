import 'package:geo/geo.dart';
import 'package:maps/marker.dart';

/// Picks the first marker of the board and makes markers that count their own taps.
final class FirstMarkerPicker implements MarkerPicker {
  const FirstMarkerPicker();

  @override
  Marker pick(List<Marker> markers) => markers.first;

  @override
  Future<Marker> create(String title) async {
    var taps = 0;
    return Marker(title, () => ++taps);
  }
}
