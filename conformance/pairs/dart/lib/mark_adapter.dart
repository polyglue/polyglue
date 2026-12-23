import 'package:conformance_pairs/conformance_pairs.dart';

import 'mark.dart';

/// Converts between the mark of the app and its representation for Dart, and rejects a negative weight in both directions.
abstract final class MarkAdapter {
  static MarkValue toRepresentation(Mark value) => MarkValue(value.label, validated(value.weight));

  static Mark fromRepresentation(MarkValue value) => Mark(value.label, validated(value.weight));

  static double validated(double weight) => weight >= 0 ? weight : throw ArgumentError('The weight is negative');
}
