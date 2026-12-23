import 'package:conformance_pairs/conformance_pairs.dart';
import 'package:conformance_rails/conformance_rails.dart';
import 'package:conformance_roads/conformance_roads.dart';
import 'package:conformance_units/conformance_units.dart';

import '../distance.dart';
import '../mark.dart';
import 'dart_model_equality.dart';
import 'dart_recorder.dart';

/// Passes the classes of the app and the types of other modules to a partner from Dart and records each passed case.
final class DartTravelConsumer {
  DartTravelConsumer(this.partner, String provider) : recorder = DartRecorder(provider);

  final TravelPartner partner;
  final DartRecorder recorder;

  Future<void> verify() async {
    await _verifyTypes();
    _verifyModules();
  }

  Future<void> _verifyTypes() async {
    _requireType(partner.nextMark(const Mark('pin', 1.5)) == const Mark('pin+', 3), 'descriptor-resolution');
    final spans = [Span('a', const Distance(1)), Span('b', const Distance(2.5))];
    final all = DartModelEquality.same(partner.twiceAll(spans, const Distance(4)), const [Distance(2), Distance(5), Distance(8)]);
    final some = DartModelEquality.same(partner.twiceAll(spans, null), const [Distance(2), Distance(5), null]);
    _requireType(all && some, 'both-conversions');
    final sent = DartRecorder.failure(() => partner.nextMark(const Mark('pin', -1)));
    final received = DartRecorder.failure(partner.wrongMark);
    _requireType(sent == PolyGlueStatus.conversionFailed && received == PolyGlueStatus.conversionFailed && await _rejectsRecords(), 'invalid-input');
    final later = await partner.laterMark(const Mark('late', 2));
    _requireType(partner.keptMark() == const Mark('pin+', 3) && later == const Mark('late+', 4), 'lifetime');
    _requireType(partner.twice(const Distance(21.5)) == const Distance(43), 'separate-module-import');
  }

  // Records of other modules hold a distance that its adapter rejects, in a call and in an async argument and result.
  Future<bool> _rejectsRecords() async {
    final wrong = Road('A1', Span('north', const Distance(-1)));
    final sent = DartRecorder.failure(() => partner.widen(wrong));
    final started = await DartRecorder.failureOf(() => partner.wrongGauge(Gauge(Width(const Distance(-1)))));
    final received = await DartRecorder.failureOf(() => partner.wrongGauge(Gauge(Width(const Distance(1)))));
    return [sent, started, received].every((status) => status == PolyGlueStatus.conversionFailed);
  }

  void _verifyModules() {
    final way = Road('A1', Span('north', const Distance(10)));
    final rail = Rail(const Distance(1.5), Span('south', const Distance(3)));
    _requireModule(DartModelEquality.same(partner.twiceAll([way.span, rail.span], null), const [Distance(20), Distance(6), null]), 'imports');
    _requireModule(partner.widen(way) == Road('A1+', Span('north', const Distance(20))), 'aliases');
    _requireModule(partner.combine(way, rail) == Span('north', const Distance(13)), 'independent-paths');
    _requireModule(partner.plan(way, rail) == Journey(way, rail, const Distance(14.5)), 'dependency-graph');
  }

  void _requireType(bool condition, String name) => recorder.require(condition, 'external-types.external.$name', 'custom-type');

  void _requireModule(bool condition, String name) => recorder.require(condition, 'modules.module.$name', 'input-output');
}
