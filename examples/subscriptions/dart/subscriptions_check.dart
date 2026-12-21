import 'dart:io';

import 'package:subscriptions/subscriptions.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

bool same(List<int> left, List<int> right) => left.length == right.length && Iterable<int>.generate(left.length).every((index) => left[index] == right[index]);

// The slot keeps only the last listener, each subscription is independent and closing the monitor ends them all.
void verifyListeners() {
  final monitor = BatteryMonitor.create();
  final first = <int>[];
  final second = <int>[];
  monitor.setListener(first.add);
  check(monitor.report(10) == 1, 'The slot reaches the first listener');
  monitor.setListener(second.add);
  check(monitor.report(20) == 1, 'The slot reaches only the second listener');
  check(same(first, [10]) && same(second, [20]), 'Each listener received its level');
  monitor.setListener(null);
  monitor.setListener(null);
  check(monitor.report(30) == 0, 'A cleared slot reaches nobody');

  final alpha = <int>[];
  final beta = <int>[];
  final one = monitor.subscribe(alpha.add);
  final two = monitor.subscribe(beta.add);
  check(monitor.report(40) == 2, 'Both subscriptions receive a level');
  one.cancel();
  one.cancel();
  check(!one.active() && two.active(), 'Cancelling one subscription leaves the other');
  check(monitor.report(50) == 1, 'Only the active subscription receives a level');
  check(same(alpha, [40]) && same(beta, [40, 50]), 'Each subscription received its levels');

  monitor.close();
  check(!two.active(), 'Closing the monitor ends its subscriptions');
  check(monitor.report(60) == 0 && same(beta, [40, 50]), 'A closed monitor reaches nobody');
}

// Closing PolyGlue fails while native code still holds a Dart listener, so it also proves the monitor released every listener it retained.
Future<void> main() async {
  try {
    verifyListeners();
  } finally {
    await PolyGlue.close();
  }

  stdout.writeln('Dart listeners and subscriptions passed');
}
