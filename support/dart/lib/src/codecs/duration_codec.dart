import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// An elapsed time. A Duration holds whole microseconds, so a finer value takes the microsecond it falls in, also below zero.
final class DurationCodec extends Codec<Duration> {
  const DurationCodec();

  static const _nanoseconds = 1000;

  // The longest whole microseconds that fit 64-bit nanoseconds.
  static const _limit = Duration(seconds: 9223372036, microseconds: 854775);

  @override
  Duration read(Reader reader) {
    final (microseconds, _) = reader.divided(_nanoseconds);
    return Duration(microseconds: microseconds);
  }

  @override
  void write(Writer writer, Duration value) {
    if (value > _limit || value < -_limit) {
      throw RangeError('$value is outside the 64-bit nanosecond range');
    }

    writer.multiplied(value.inMicroseconds, _nanoseconds);
  }
}
