import 'dart:typed_data';

import 'package:harbor/harbor.dart';

import 'dart_crew.dart';

/// A Dart pilot whose lists hold references and a last label that is not valid text, so no list ever reaches C++.
final class DartPilot implements Pilot {
  DartPilot({this.failure = 'The pilot crashed', this.stream = const Stream<int>.empty()});

  static const invalidLabel = '\uD800';

  final Object failure;
  final Stream<int> stream;
  final photo = PolyGlueData.copyOf(Uint8List.fromList([1, 2, 3]));

  @override
  List<Berth> berths(Boat boat) => [Berth(boat, 'north'), Berth(boat, invalidLabel)];

  @override
  List<Shift> shifts() => [Shift(DartCrew(), photo, 'day'), Shift(DartCrew(), photo, invalidLabel)];

  @override
  int crash() => throw failure;

  @override
  Stream<int> tides() => stream;
}
