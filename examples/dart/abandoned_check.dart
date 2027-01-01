import 'dart:io';
import 'dart:isolate';

import 'package:arithmetic/arithmetic.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

bool resetFailsWith(Probe probe, PolyGlueStatus status) {
  try {
    probe.reset();
  } on PolyGlueError catch (error) {
    return error.status == status;
  }

  return false;
}

// Starts an isolate group that sets a probe, calls it once, ends the group with a call still queued and waits for the empty slot, as each generation of a Flutter hot restart does.
Future<void> runGeneration(Probe? earlier) async {
  final ready = ReceivePort();
  final exited = ReceivePort();
  await Isolate.spawnUri(Platform.script.resolve('abandoned_isolate.dart'), const [], ready.sendPort, onExit: exited.sendPort);
  final end = await ready.first as SendPort;

  // A service reference follows the slot, so one taken from an earlier generation reaches this one.
  final probe = earlier ?? ServiceRegistry.get(probeService);
  probe.reset();

  final resets = ReceivePort();
  end.send(resets.sendPort);
  check(await resets.first == 1, 'The isolate runs only the calls made to its own generation');
  check(resetFailsWith(probe, PolyGlueStatus.closedContext), 'A call queued on an isolate that ends must fail');
  await exited.first;

  final deadline = DateTime.now().add(const Duration(seconds: 10));
  while (ServiceRegistry.contains(probeService)) {
    check(DateTime.now().isBefore(deadline), 'The ended isolate must leave the probe slot empty');
    await Future<void>.delayed(const Duration(milliseconds: 10));
  }

  check(resetFailsWith(probe, PolyGlueStatus.missingService), 'The reference meets the empty slot');
}

// An isolate group that ends without closing PolyGlue leaves no implementation in a slot, and a call queued on it never reaches the generation that follows.
Future<void> main() async {
  await PolyGlue.load();
  check(!ServiceRegistry.contains(probeService), 'The probe slot starts empty');
  await runGeneration(null);
  await runGeneration(ServiceRegistry.get(probeService));
  await PolyGlue.close();
  print('Dart isolate end passed');
}
