import 'package:geo/geo.dart';

/// The compass of the app. The IDL names this class, so the first read from any language creates it and the app never sets it.
final class DartCompass implements Compass {
  DartCompass() {
    created++;
  }

  /// How many compasses the app created, so the check can prove there is one.
  static int created = 0;

  @override
  String heading() => 'Heading $created';
}
