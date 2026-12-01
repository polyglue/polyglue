import 'scalar_values.dart';

/// An exact signed elapsed time in nanoseconds.
final class PolyGlueDuration implements Comparable<PolyGlueDuration> {
  /// Creates the duration of [nanoseconds], and throws a [RangeError] outside the signed 64-bit range.
  PolyGlueDuration.fromNanoseconds(BigInt nanoseconds) : nanoseconds = checkedBigInt(nanoseconds, true);

  /// Takes the exact length of [value], and throws a [RangeError] when it does not fit 64-bit nanoseconds.
  PolyGlueDuration.fromDuration(Duration value) : nanoseconds = checkedBigInt(BigInt.from(value.inMicroseconds) * _nanosecondsPerMicrosecond, true);

  /// Decodes a duration that native code sent as a signed 64-bit word.
  PolyGlueDuration.decode(int word) : nanoseconds = decodeBigInt(word, true);

  final BigInt nanoseconds;

  /// The signed 64-bit word native code receives.
  int encode() => nanoseconds.toSigned(64).toInt();

  /// The [Duration] of this length, and throws an [ArgumentError] when it is not a whole number of microseconds, because [Duration] would round it.
  Duration toDuration() {
    if (nanoseconds.remainder(_nanosecondsPerMicrosecond) != BigInt.zero) {
      throw ArgumentError('$this is not a whole number of microseconds');
    }

    return Duration(microseconds: (nanoseconds ~/ _nanosecondsPerMicrosecond).toInt());
  }

  static final _nanosecondsPerMicrosecond = BigInt.from(1000);

  @override
  int compareTo(PolyGlueDuration other) => nanoseconds.compareTo(other.nanoseconds);

  @override
  bool operator ==(Object other) => other is PolyGlueDuration && other.nanoseconds == nanoseconds;

  @override
  int get hashCode => nanoseconds.hashCode;

  @override
  String toString() => 'PolyGlueDuration($nanoseconds ns)';
}
