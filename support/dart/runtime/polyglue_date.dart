import 'polyglue_error.dart';

/// A calendar date without a time zone, from year 1 to 9999 in the proleptic Gregorian calendar.
final class PolyGlueDate implements Comparable<PolyGlueDate> {
  /// Creates the date, and throws an [ArgumentError] for a month, day or year outside the calendar range.
  PolyGlueDate(int year, int month, int day) : daysSinceEpoch = _days(year, month, day);

  /// Creates the date that is [days] days after 1970-01-01, and throws a [RangeError] outside years 1 to 9999.
  PolyGlueDate.fromDaysSinceEpoch(int days) : daysSinceEpoch = RangeError.checkValueInInterval(days, minDays, maxDays, 'days');

  /// Takes the calendar date of [value] in its own time zone.
  factory PolyGlueDate.fromDateTime(DateTime value) => PolyGlueDate(value.year, value.month, value.day);

  /// Decodes a date that native code sent, which must be inside the calendar range.
  factory PolyGlueDate.decode(int word) {
    if (word < minDays || word > maxDays) {
      throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
    }

    return PolyGlueDate.fromDaysSinceEpoch(word);
  }

  static const minDays = -719162;
  static const maxDays = 2932896;

  /// The number of days after 1970-01-01, negative before it.
  final int daysSinceEpoch;

  int get year => _civil().$1;

  int get month => _civil().$2;

  int get day => _civil().$3;

  /// The UTC midnight that starts this date.
  DateTime toDateTime() => DateTime.utc(year, month, day);

  @override
  int compareTo(PolyGlueDate other) => daysSinceEpoch.compareTo(other.daysSinceEpoch);

  @override
  bool operator ==(Object other) => other is PolyGlueDate && other.daysSinceEpoch == daysSinceEpoch;

  @override
  int get hashCode => daysSinceEpoch.hashCode;

  @override
  String toString() {
    final (year, month, day) = _civil();
    return '${year.toString().padLeft(4, '0')}-${month.toString().padLeft(2, '0')}-${day.toString().padLeft(2, '0')}';
  }

  // The days-from-civil algorithm counts in 400-year eras of 146097 days.
  static int _days(int year, int month, int day) {
    if (year < 1 || year > 9999 || month < 1 || month > 12 || day < 1 || day > _monthLength(year, month)) {
      throw ArgumentError('$year-$month-$day is not a calendar date from year 1 to 9999');
    }

    final shifted = month <= 2 ? year - 1 : year;
    final era = (shifted >= 0 ? shifted : shifted - 399) ~/ 400;
    final yearOfEra = shifted - era * 400;
    final dayOfYear = (153 * (month > 2 ? month - 3 : month + 9) + 2) ~/ 5 + day - 1;
    final dayOfEra = yearOfEra * 365 + yearOfEra ~/ 4 - yearOfEra ~/ 100 + dayOfYear;
    return era * 146097 + dayOfEra - 719468;
  }

  (int, int, int) _civil() {
    final shifted = daysSinceEpoch + 719468;
    final era = (shifted >= 0 ? shifted : shifted - 146096) ~/ 146097;
    final dayOfEra = shifted - era * 146097;
    final yearOfEra = (dayOfEra - dayOfEra ~/ 1460 + dayOfEra ~/ 36524 - dayOfEra ~/ 146096) ~/ 365;
    final dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra ~/ 4 - yearOfEra ~/ 100);
    final monthIndex = (5 * dayOfYear + 2) ~/ 153;
    final day = dayOfYear - (153 * monthIndex + 2) ~/ 5 + 1;
    final month = monthIndex < 10 ? monthIndex + 3 : monthIndex - 9;
    return (yearOfEra + era * 400 + (month <= 2 ? 1 : 0), month, day);
  }

  static int _monthLength(int year, int month) {
    if (month == 2) {
      return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0) ? 29 : 28;
    }

    return const [4, 6, 9, 11].contains(month) ? 30 : 31;
  }
}
