import 'distance.dart';

/// Converts between the distance of the app and its meters for Dart, and rejects a negative distance in both directions.
abstract final class DistanceAdapter {
  static double toRepresentation(Distance value) => validated(value.meters);

  static Distance fromRepresentation(double value) => Distance(validated(value));

  static double validated(double meters) => meters >= 0 ? meters : throw ArgumentError('The distance is negative');
}
