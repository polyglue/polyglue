import 'dart:typed_data';

import 'dart_model_equality.dart';

/// The case values of Dart, written apart from those of every other host.
abstract final class DartCases {
  static const booleans = [('scalars.bool.false', false), ('scalars.bool.true', true)];
  static final int8 = _integers('int8', -0x80, 0x7F, 0);
  static final int16 = _integers('int16', -0x8000, 0x7FFF, 0);
  static final int32 = _integers('int32', -0x80000000, 0x7FFFFFFF, 0);
  static final int64 = _integers('int64', BigInt.parse('-9223372036854775808'), BigInt.parse('9223372036854775807'), BigInt.zero);
  static final uint8 = _integers('uint8', 0, 0xFF, 0);
  static final uint16 = _integers('uint16', 0, 0xFFFF, 0);
  static final uint32 = _integers('uint32', 0, 0xFFFFFFFF, 0);
  static final uint64 = _integers('uint64', BigInt.zero, BigInt.parse('18446744073709551615'), BigInt.zero);

  /// The smallest and the largest number of 32 bits, which Dart holds as numbers of 64 bits.
  static final float32 = _floats('float32', 1.401298464324817e-45, 3.4028234663852886e+38);
  static final float64 = _floats('float64', double.minPositive, double.maxFinite);

  /// The accents of the word are separate code points, so a host that normalizes text fails.
  static const texts = [('strings.string.empty', ''), ('strings.string.unicode', 'Ac\u0327a\u0303o \u6771\u4EAC \u{1F389}'), ('strings.string.embedded-nul', 'a\u0000b')];
  static final bytes = [
    ('strings.bytes.empty', Uint8List(0)),
    ('strings.bytes.embedded-nul', Uint8List.fromList([0, 1, 0, 255])),
    ('strings.bytes.large', Uint8List.fromList([for (var index = 0; index < 1 << 20; ++index) index * 31 % 251])),
  ];

  /// A surrogate without its pair has no UTF-8 form.
  static const malformedText = 'a\uD800b';

  /// The value after a known one. The first match counts, because the minimum of an unsigned type is zero.
  static T follow<T>(List<(String, T)> table, T value) {
    final index = table.indexWhere((entry) => same(entry.$2, value));

    if (index < 0) {
      throw ArgumentError('Dart received a value that is not a case');
    }

    return table[(index + 1) % table.length].$2;
  }

  /// Dart finds both zeros equal, so their signs count too, and every NaN is equal.
  static bool same(Object? left, Object? right) => switch ((left, right)) {
    (final double first, final double second) => (first.isNaN && second.isNaN) || (first == second && first.isNegative == second.isNegative),
    _ => DartModelEquality.same(left, right),
  };

  static List<(String, T)> _integers<T>(String type, T minimum, T maximum, T zero) => [('scalars.$type.minimum', minimum), ('scalars.$type.maximum', maximum), ('scalars.$type.zero', zero)];

  static List<(String, double)> _floats(String type, double subnormal, double maximum) => [('scalars.$type.negative-zero', -0.0), ('scalars.$type.nan', double.nan), ('scalars.$type.infinity', double.infinity), ('scalars.$type.subnormal', subnormal), ('scalars.$type.maximum', maximum)];
}
