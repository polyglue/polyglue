import 'package:conformance_pairs/conformance_pairs.dart';

/// The dates, times, identifiers, enums and flags of Dart.
abstract final class DartStampCases {
  static final dates = [('time-uuid.date.calendar', DateTime.utc(2024, 2, 29)), ('time-uuid.date.timezone-independence', DateTime.utc(9999, 12, 31))];
  static const times = [('time-uuid.time.time-of-day', Duration(hours: 9, minutes: 30)), ('time-uuid.time.end-of-day', Duration(hours: 23, minutes: 59, seconds: 59, microseconds: 999999))];
  static final timestamps = [('time-uuid.timestamp.utc-instant', DateTime.utc(2001, 9, 9, 1, 46, 40)), ('time-uuid.timestamp.precision', DateTime.utc(1969, 12, 31, 23, 59, 59, 999))];
  static const durations = [('time-uuid.duration.precision', Duration(hours: 48, microseconds: 1)), ('time-uuid.duration.negative', Duration(milliseconds: -1500, microseconds: -1))];
  static const uuids = [('', 'ffeeddcc-bbaa-4988-8766-554433221100'), ('time-uuid.uuid.canonical-bytes', '00112233-4455-4677-8899-aabbccddeeff')];
  static const levels = [('', Level.low), ('', Level.middle), ('named-types.enum.members', Level.high)];
  static final accesses = [('', Access(0)), ('', Access.back), ('named-types.flags.combined', Access.front | Access.roof)];
  static final badges = [('', Badge(Level.low, Access.front | Access.roof)), ('', Badge(Level.high, Access(0)))];

  /// The day after the last one that crosses.
  static final distantDate = DateTime.utc(10000);

  /// Bits that no flag has, which fail when they cross.
  static const unknownAccess = Access(4);

  /// Dart has no level with this number, so an implementation can only refuse to return one.
  static Level unknownLevel() => Level.values.firstWhere((level) => level.rawValue == 99, orElse: () => throw const PolyGlueError(PolyGlueStatus.invalidArgument));
}
