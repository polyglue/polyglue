import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A time of day as the Duration since midnight, which is less than one day.
final class TimeCodec extends Codec<Duration> {
  const TimeCodec();

  @override
  Duration read(Reader reader) {
    final (microseconds, _) = reader.divided(1);
    return Duration(microseconds: microseconds);
  }

  @override
  void write(Writer writer, Duration value) => writer.multiplied(RangeError.checkValueInInterval(value.inMicroseconds, 0, Duration.microsecondsPerDay - 1, 'microseconds since midnight'), 1);
}
