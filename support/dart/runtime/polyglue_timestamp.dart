import 'scalar_values.dart';

/// An exact UTC instant, counted in microseconds since 1970-01-01T00:00:00Z without leap seconds.
final class PolyGlueTimestamp implements Comparable<PolyGlueTimestamp> {
  /// Creates the instant [microseconds] after the epoch, and throws a [RangeError] outside the signed 64-bit range.
  PolyGlueTimestamp.fromMicrosecondsSinceEpoch(BigInt microseconds) : microsecondsSinceEpoch = checkedBigInt(microseconds, true);

  /// Takes the exact instant of [value], which has microsecond precision.
  PolyGlueTimestamp.fromDateTime(DateTime value) : microsecondsSinceEpoch = BigInt.from(value.microsecondsSinceEpoch);

  /// Decodes an instant that native code sent as a signed 64-bit word.
  PolyGlueTimestamp.decode(int word) : microsecondsSinceEpoch = decodeBigInt(word, true);

  final BigInt microsecondsSinceEpoch;

  /// The signed 64-bit word native code receives.
  int encode() => microsecondsSinceEpoch.toSigned(64).toInt();

  /// The UTC [DateTime] of this instant, and throws a [RangeError] when [DateTime] cannot represent it.
  DateTime toDateTime() {
    if (microsecondsSinceEpoch.abs() > _dateTimeLimit) {
      throw RangeError('$this is outside the DateTime range');
    }

    return DateTime.fromMicrosecondsSinceEpoch(microsecondsSinceEpoch.toInt(), isUtc: true);
  }

  static final _dateTimeLimit = BigInt.parse('8640000000000000000');

  @override
  int compareTo(PolyGlueTimestamp other) => microsecondsSinceEpoch.compareTo(other.microsecondsSinceEpoch);

  @override
  bool operator ==(Object other) => other is PolyGlueTimestamp && other.microsecondsSinceEpoch == microsecondsSinceEpoch;

  @override
  int get hashCode => microsecondsSinceEpoch.hashCode;

  @override
  String toString() => 'PolyGlueTimestamp($microsecondsSinceEpoch µs)';
}
