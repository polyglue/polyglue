import 'dart:io';
import 'dart:isolate';

import 'package:arithmetic/arithmetic.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

// An isolate group that ends without closing PolyGlue leaves no implementation in a slot, and observers hear the slot empty.
Future<void> main() async {
  await PolyGlue.load();
  check(!ServiceRegistry.contains<Probe>(), 'The probe slot starts empty');
  var signals = 0;
  final subscription = ServiceRegistry.observe<Probe>().listen((_) => signals++);

  final ready = ReceivePort();
  final exited = ReceivePort();
  await Isolate.spawnUri(Platform.script.resolve('abandoned_isolate.dart'), const [], ready.sendPort, onExit: exited.sendPort);
  check(await ready.first == true, 'The other isolate sets its probe');
  await exited.first;

  final deadline = DateTime.now().add(const Duration(seconds: 10));
  while (ServiceRegistry.contains<Probe>()) {
    check(DateTime.now().isBefore(deadline), 'The ended isolate must leave the probe slot empty');
    await Future<void>.delayed(const Duration(milliseconds: 10));
  }

  while (signals < 3) {
    check(DateTime.now().isBefore(deadline), 'Observers must hear the set and the clear');
    await Future<void>.delayed(const Duration(milliseconds: 10));
  }

  await subscription.cancel();
  await PolyGlue.close();
  print('Dart isolate end passed');
}
