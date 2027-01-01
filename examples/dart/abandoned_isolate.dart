import 'dart:io';
import 'dart:isolate';

import 'package:arithmetic/arithmetic.dart';

import 'checking_provider.dart';

// Runs in its own isolate group, sets a Dart probe and ends without closing PolyGlue once it is told to, as an isolate does in a Flutter hot restart.
Future<Never> main(List<String> arguments, SendPort ready) async {
  await PolyGlue.load();
  final highBit = BigInt.one << 63;
  final provider = CheckingProvider(-highBit, highBit - BigInt.one, (BigInt.one << 64) - BigInt.one, highBit);
  ServiceRegistry.set(probeService, provider);
  final end = ReceivePort();
  ready.send(end.sendPort);
  final answer = await end.first as SendPort;
  answer.send(provider.resets);
  // The event loop stands still here, so a call that arrives now is still queued when the isolate ends. The open attachment keeps the isolate alive, so it ends at once, as a hot restart ends it.
  sleep(const Duration(seconds: 2));
  Isolate.exit();
}
