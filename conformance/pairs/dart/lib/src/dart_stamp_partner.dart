import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_cases.dart';
import 'dart_stamp_cases.dart';

/// The partner that Dart implements for dates, times, identifiers, enums and flags.
final class DartStampPartner implements StampPartner {
  @override
  PolyGlueDate nextDate(PolyGlueDate value) => DartCases.follow(DartStampCases.dates, value);

  @override
  PolyGlueTimestamp nextTimestamp(PolyGlueTimestamp value) => DartCases.follow(DartStampCases.timestamps, value);

  @override
  PolyGlueDuration nextDuration(PolyGlueDuration value) => DartCases.follow(DartStampCases.durations, value);

  @override
  PolyGlueUuid nextUuid(PolyGlueUuid value) => DartCases.follow(DartStampCases.uuids, value);

  @override
  Level nextLevel(Level value) => DartCases.follow(DartStampCases.levels, value);

  @override
  Access nextAccess(Access value) => DartCases.follow(DartStampCases.accesses, value);

  @override
  Badge nextBadge(Badge value) => DartCases.follow(DartStampCases.badges, value);

  @override
  List<Badge> reversedBadges(List<Badge> value) => value.reversed.toList();

  @override
  PolyGlueDate echoDate(PolyGlueDate value) => value;

  @override
  PolyGlueTimestamp echoTimestamp(PolyGlueTimestamp value) => value;

  @override
  PolyGlueDuration echoDuration(PolyGlueDuration value) => value;

  @override
  PolyGlueUuid echoUuid(PolyGlueUuid value) => value;

  @override
  Level echoLevel(Level value) => value;

  @override
  Access echoAccess(Access value) => value;

  @override
  PolyGlueDate distantDate() => DartStampCases.distantDate();

  @override
  Level unknownLevel() => DartStampCases.unknownLevel();

  @override
  Access unknownAccess() => DartStampCases.unknownAccess();
}
