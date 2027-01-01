import 'package:conformance_pairs/conformance_pairs.dart';
import 'package:conformance_rails/conformance_rails.dart';
import 'package:conformance_roads/conformance_roads.dart';
import 'package:conformance_units/conformance_units.dart';

import '../distance.dart';
import '../mark.dart';

/// The partner that Dart implements for external types and the types of other modules.
final class DartTravelPartner implements TravelPartner {
  Mark? _kept;

  @override
  Mark nextMark(Mark mark) => _kept = _follow(mark);

  @override
  Mark keptMark() => _kept ?? (throw StateError('The Dart partner keeps no mark'));

  @override
  Future<Mark> laterMark(Mark mark) => Future.delayed(const Duration(milliseconds: 1), () => _follow(mark));

  @override
  Mark wrongMark() => const Mark('wrong', -1);

  @override
  Distance twice(Distance length) => Distance(length.meters * 2);

  @override
  List<Distance?> twiceAll(List<Span> spans, Distance? extra) => [for (final span in spans) twice(span.length), extra == null ? null : twice(extra)];

  @override
  Road widen(Road way) => Road('${way.name}+', Span(way.span.start, twice(way.span.length)));

  @override
  Future<Gauge> wrongGauge(Gauge gauge) => Future.delayed(const Duration(milliseconds: 1), () => Gauge(Width(const Distance(-1))));

  @override
  Span combine(Road way, Rail rail) => Span(way.span.start, Distance(way.span.length.meters + rail.span.length.meters));

  @override
  Journey plan(Road way, Rail rail) => Journey(way, rail, Distance(combine(way, rail).length.meters + rail.gauge.meters));

  static Mark _follow(Mark mark) => Mark('${mark.label}+', mark.weight * 2);
}
