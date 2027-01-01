import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_cases.dart';
import 'dart_stamp_cases.dart';

/// The partner that Dart implements for dates, times, identifiers, enums and flags.
final class DartStampPartner implements StampPartner {
  @override
  DateTime nextDate(DateTime value) => DartCases.follow(DartStampCases.dates, value);

  @override
  Duration nextTime(Duration value) => DartCases.follow(DartStampCases.times, value);

  @override
  DateTime nextTimestamp(DateTime value) => DartCases.follow(DartStampCases.timestamps, value);

  @override
  Duration nextDuration(Duration value) => DartCases.follow(DartStampCases.durations, value);

  @override
  String nextUuid(String value) => DartCases.follow(DartStampCases.uuids, value);

  @override
  Level nextLevel(Level value) => DartCases.follow(DartStampCases.levels, value);

  @override
  Access nextAccess(Access value) => DartCases.follow(DartStampCases.accesses, value);

  @override
  Badge nextBadge(Badge value) => DartCases.follow(DartStampCases.badges, value);

  @override
  List<Badge> reversedBadges(List<Badge> value) => value.reversed.toList();

  @override
  DateTime echoDate(DateTime value) => value;

  @override
  Duration echoTime(Duration value) => value;

  @override
  DateTime echoTimestamp(DateTime value) => value;

  @override
  Duration echoDuration(Duration value) => value;

  @override
  String echoUuid(String value) => value;

  @override
  Level echoLevel(Level value) => value;

  @override
  Access echoAccess(Access value) => value;

  @override
  DateTime distantDate() => DartStampCases.distantDate;

  @override
  Level unknownLevel() => DartStampCases.unknownLevel();

  @override
  Access unknownAccess() => DartStampCases.unknownAccess;
}
