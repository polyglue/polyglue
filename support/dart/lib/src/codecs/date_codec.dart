import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A calendar day as a DateTime at UTC midnight. Only the year, month and day of a DateTime cross, so a time zone never moves the day.
final class DateCodec extends Codec<DateTime> {
  const DateCodec();

  @override
  DateTime read(Reader reader) {
    final (days, _) = reader.divided(1);
    return DateTime.fromMillisecondsSinceEpoch(days * Duration.millisecondsPerDay, isUtc: true);
  }

  @override
  void write(Writer writer, DateTime value) {
    RangeError.checkValueInInterval(value.year, 1, 9999, 'year');
    writer.multiplied(DateTime.utc(value.year, value.month, value.day).millisecondsSinceEpoch ~/ Duration.millisecondsPerDay, 1);
  }
}
