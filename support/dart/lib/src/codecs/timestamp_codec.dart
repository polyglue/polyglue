import '../bridge/reader.dart';
import '../bridge/writer.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import 'codec.dart';

/// An instant as a DateTime in UTC.
final class TimestampCodec extends Codec<DateTime> {
  const TimestampCodec();

  static const _millisecondLimit = 8640000000000000;

  @override
  DateTime read(Reader reader) {
    final (milliseconds, microseconds) = reader.divided(Duration.microsecondsPerMillisecond);

    if (milliseconds < -_millisecondLimit || milliseconds > _millisecondLimit || (milliseconds == _millisecondLimit && microseconds > 0)) {
      throw const PolyGlueError(PolyGlueStatus.conversionFailed, PolyGlueErrorDetails('', 'conversion', 'The timestamp is outside the range of a DateTime'));
    }

    return DateTime.fromMillisecondsSinceEpoch(milliseconds, isUtc: true).add(Duration(microseconds: microseconds));
  }

  @override
  void write(Writer writer, DateTime value) {
    // The microsecond counts forward from the millisecond, also before 1970.
    writer.multiplied(value.millisecondsSinceEpoch, Duration.microsecondsPerMillisecond, value.microsecond);
  }
}
