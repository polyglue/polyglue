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

// Answers only after a pause, or refuses, and notes whether a level arrived while it was still busy with another.
final class SlowListener implements LevelListener {
  SlowListener({this.refuses = false});

  final bool refuses;
  final levels = <int>[];
  bool overlapped = false;
  bool _busy = false;

  @override
  Future<void> receive(int level) async {
    overlapped = overlapped || _busy;
    _busy = true;
    await Future<void>.delayed(const Duration(milliseconds: 2));
    levels.add(level);
    _busy = false;

    if (refuses) {
      throw StateError('The listener is full');
    }
  }
}

// The feed waits for every listener before the next level, so none is lost, repeated or delivered twice at once.
Future<void> deliverEveryLevel() async {
  final feed = LevelFeed.create(8);
  final slot = SlowListener();
  final other = SlowListener();
  await feed.setListener(slot);
  final subscription = await feed.subscribe(other);

  final counts = await Future.wait([feed.publish(1), feed.publish(2), feed.publish(3)]);
  check(same(counts, [2, 2, 2]), 'Every level reaches both listeners');
  check(same(slot.levels, [1, 2, 3]) && same(other.levels, [1, 2, 3]), 'Every listener receives every level in order');
  check(!slot.overlapped && !other.overlapped, 'A listener has one level at a time');

  final refusing = SlowListener(refuses: true);
  await feed.setListener(refusing);
  PolyGlueStatus? status;

  try {
    await feed.publish(4);
  } on PolyGlueError catch (error) {
    status = error.status;
  }

  check(status == PolyGlueStatus.providerFailed, 'The publisher hears about a listener that failed');
  check(same(refusing.levels, [4]) && other.levels.last == 4, 'The other listeners still receive the level');

  await feed.setListener(null);
  await subscription.cancel();
  await subscription.cancel();
  check(!subscription.active() && await feed.publish(5) == 0, 'Nobody listens any more');
  check(slot.levels.length == 3, 'A replaced listener receives nothing more');
  await feed.close();
}

// Finds a check right when it accepts the first level and refuses the second.
final class LimitAuditor implements LevelAuditor {
  @override
  Future<bool> audit(LevelCheck check) async => await check(1) && !await check(2);
}

// The meter asks a function about the next level only after the future of the one before it completed.
Future<void> measureInOrder() async {
  final listener = SlowListener();
  final safe = await LevelMeter.create().measure(5, (level) async {
    await listener.receive(level);
    return level <= 3;
  });
  check(safe == 3, 'The meter counts the safe levels');
  check(same(listener.levels, [1, 2, 3, 4, 5]) && !listener.overlapped, 'The meter waits for each answer');

  PolyGlueStatus? status;

  try {
    await LevelMeter.create().measure(1, (level) async => throw StateError('The sensor is offline'));
  } on PolyGlueError catch (error) {
    status = error.status;
  }

  check(status == PolyGlueStatus.providerFailed, 'The caller hears about a check that failed');
}

// Every place that holds a check asks it, and Dart asks the ones that C++ hands over.
Future<void> askEveryCheck() async {
  const label = LevelUnit.percent + LevelUnit.milliVolt;
  check(label == '%mV "raw"' && LevelMark.unknown == -1 && LevelMark.percent == BigInt.from(-100) && LevelMark.lowest == -(BigInt.one << 63), 'A name holds plain values');
  check(LevelMark.strict && (LevelMark.step - 0.1).abs() < 1e-7 && LevelAuditor.firstLevel == 1 && LevelMeter.lastLevel == 100, 'Every interface can hold constants');
  final meter = LevelMeter.create();
  Future<bool> safe(int level) async => true;
  Future<bool> unsafe(int level) async => false;
  meter.begin(1, (level) async {
    await Future<void>.delayed(const Duration(milliseconds: 2));
    return level == 1;
  });
  check(await meter.outcome(), 'The check of an ended call still answers');
  meter.keep(safe);
  check(await meter.recheck(1), 'The meter keeps the check');
  meter.keep(null);
  check(!await meter.recheck(1), 'The meter dropped the check');
  check(await meter.annotate(7, (level, unit) async => '$level$unit') == '7%', 'An async callback labels a level later');

  final limit = meter.limit(2);
  check(await limit(2) && !await limit(3), 'Dart asks a returned check');
  check(await meter.measure(5, limit) == 2, 'A returned check crosses back');
  check(await meter.apply(LevelRule('backup', unsafe, backup: safe)), 'A rule asks its backup');
  check(!await meter.apply(LevelRule('strict', unsafe)), 'A rule works without a backup');
  check(await meter.tally([safe, unsafe, limit]) == 2, 'A list holds checks');
  check(await meter.inspect(LimitAuditor(), 1), 'An implementation asks the check it receives');
  final exchanged = await meter.exchange((auditor, received) async {
    final first = await auditor.audit(received);
    return (level) async => first && level == 2;
  });
  check(exchanged, 'An async callback receives and returns references');
}

// Closing PolyGlue fails while native code still holds a Dart listener, so it also proves the monitor released every listener it retained.
Future<void> main() async {
  try {
    verifyListeners();
    await deliverEveryLevel();
    await measureInOrder();
    await askEveryCheck();
  } finally {
    await PolyGlue.close();
  }

  stdout.writeln('Dart listeners and subscriptions passed');
}
