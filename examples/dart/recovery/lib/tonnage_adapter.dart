import 'tonnage.dart';

/// Converts between the app's Tonnage and the tons that cross languages, and refuses a negative weight.
final class TonnageAdapter {
  const TonnageAdapter._();

  static double toRepresentation(Tonnage value) => value.tons;

  static Tonnage fromRepresentation(double value) {
    if (value < 0) {
      throw ArgumentError('A weight is never negative');
    }

    return Tonnage(value);
  }
}
