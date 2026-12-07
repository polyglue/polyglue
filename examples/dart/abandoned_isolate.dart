import 'dart:isolate';

import 'package:arithmetic/arithmetic.dart';

import 'checking_provider.dart';

// Runs in its own isolate group, sets a Dart probe and ends without closing PolyGlue, as an isolate does in a Flutter hot restart.
Future<void> main(List<String> arguments, SendPort ready) async {
  await PolyGlue.load();
  final highBit = BigInt.one << 63;
  ServiceRegistry.set<Probe>(CheckingProvider(-highBit, highBit - BigInt.one, (BigInt.one << 64) - BigInt.one, highBit));
  ready.send(ServiceRegistry.contains<Probe>());
}
