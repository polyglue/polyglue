import 'distance.dart';

/// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
final class DistanceAdapter {
  const DistanceAdapter._();

  static double toRepresentation(Distance value) => validated(value.meters);

  static Distance fromRepresentation(double value) => Distance(validated(value));

  static double validated(double meters) {
    if (!meters.isFinite || meters < 0.0) {
      throw ArgumentError('The distance is negative');
    }

    return meters;
  }
}
