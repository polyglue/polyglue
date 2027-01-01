import 'dart:typed_data';

import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_model_equality.dart';

/// Bytes that count up from the first one, and their sum.
abstract final class DartBytes {
  static Uint8List range(int first, int size) => Uint8List.fromList([for (var index = 0; index < size; ++index) first + index]);

  static PolyGlueData create(int first, int size) => PolyGlueData.allocate(size)..write(range(first, size));

  static bool are(PolyGlueData data, int first, int size) => DartModelEquality.same(data.toBytes(), range(first, size));

  static int sum(PolyGlueData data) => data.toBytes().fold(0, (sum, value) => sum + value);
}
