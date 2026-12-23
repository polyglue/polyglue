import 'package:conformance_pairs/conformance_pairs.dart';

/// The dates, times, identifiers, enums and flags of Dart.
abstract final class DartStampCases {
  static final dates = [('time-uuid.date.calendar', PolyGlueDate(2024, 2, 29)), ('time-uuid.date.timezone-independence', PolyGlueDate(9999, 12, 31))];
  static final timestamps = [('time-uuid.timestamp.utc-instant', PolyGlueTimestamp.fromMicrosecondsSinceEpoch(BigInt.from(1000000000000000))), ('time-uuid.timestamp.precision', PolyGlueTimestamp.fromMicrosecondsSinceEpoch(-BigInt.one))];
  static final durations = [('time-uuid.duration.precision', PolyGlueDuration.fromNanoseconds(BigInt.from(172800000000001))), ('time-uuid.duration.negative', PolyGlueDuration.fromNanoseconds(BigInt.from(-1500000001)))];
  static final uuids = [('', PolyGlueUuid.parse('ffeeddcc-bbaa-4988-8766-554433221100')), ('time-uuid.uuid.canonical-bytes', PolyGlueUuid.parse('00112233-4455-4677-8899-aabbccddeeff'))];
  static const levels = [('', Level.Low), ('', Level.Middle), ('named-types.enum.members', Level.High)];
  static final accesses = [('', Access.fromBits(0)), ('', Access.Back), ('named-types.flags.combined', Access.Front | Access.Roof)];
  static final badges = [('', Badge(Level.Low, Access.Front | Access.Roof)), ('', Badge(Level.High, Access.fromBits(0)))];

  /// Dart has no value for these, so building one throws.
  static PolyGlueDate distantDate() => PolyGlueDate.fromDaysSinceEpoch(PolyGlueDate.maxDays + 1);

  static Level unknownLevel() => Level.fromRawValue(99);

  static Access unknownAccess() => Access.fromBits(4);
}
