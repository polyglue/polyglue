import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_model_equality.dart';
import 'dart_recorder.dart';
import 'dart_stamp_cases.dart';

/// Calls every operation of a stamp partner from Dart and records each passed case.
final class DartStampConsumer {
  DartStampConsumer(this.partner, this.recorder);

  final StampPartner partner;
  final DartRecorder recorder;

  void verify() {
    recorder.run(DartStampCases.dates, partner.nextDate, partner.echoDate);
    recorder.run(DartStampCases.times, partner.nextTime, partner.echoTime);
    recorder.run(DartStampCases.timestamps, partner.nextTimestamp, partner.echoTimestamp);
    recorder.run(DartStampCases.durations, partner.nextDuration, partner.echoDuration);
    recorder.run(DartStampCases.uuids, partner.nextUuid, partner.echoUuid);
    recorder.run(DartStampCases.levels, partner.nextLevel, partner.echoLevel);
    recorder.run(DartStampCases.accesses, partner.nextAccess, partner.echoAccess);
    _verifyBadges();
    _verifyRejections();
  }

  // Enums and flags travel as record fields and inside list elements.
  void _verifyBadges() {
    final [(_, low), (_, high)] = DartStampCases.badges;
    final same = partner.nextBadge(low) == high && DartModelEquality.same(partner.reversedBadges([low, low, high]), [high, low, low]);
    recorder.require(same, 'named-types.enum.members', 'record-and-collection');
    recorder.require(same, 'named-types.flags.combined', 'record-and-collection');
  }

  // Dart has no unknown member and refuses to send unknown bits or a distant date, so none reaches the provider, and a provider that returns one fails its call.
  void _verifyRejections() {
    recorder.require(_refusesDistantDate() && DartRecorder.failure(partner.distantDate) != null, 'time-uuid.date.out-of-range', 'invalid-values');
    recorder.require(DartRecorder.failure(DartStampCases.unknownLevel) == PolyGlueStatus.invalidArgument && DartRecorder.failure(partner.unknownLevel) != null, 'named-types.enum.unknown-value', 'invalid-values');
    recorder.require(DartRecorder.failure(() => partner.echoAccess(DartStampCases.unknownAccess)) == PolyGlueStatus.invalidArgument && DartRecorder.failure(partner.unknownAccess) != null, 'named-types.flags.unknown-bits', 'invalid-values');
  }

  bool _refusesDistantDate() {
    try {
      partner.echoDate(DartStampCases.distantDate);
    } on RangeError {
      return true;
    }

    return false;
  }
}
