import 'dart:isolate';

import 'package:arithmetic/arithmetic.dart';

import 'checking_provider.dart';

// Runs in its own isolate group, sets a Dart probe and ends without closing PolyGlue, as an isolate does in a Flutter hot restart.
Future<Never> main(List<String> arguments, SendPort ready) async {
  await PolyGlue.load();
  final highBit = BigInt.one << 63;
  ServiceRegistry.set<Probe>(CheckingProvider(-highBit, highBit - BigInt.one, (BigInt.one << 64) - BigInt.one, highBit));
  // The open attachment keeps the isolate alive, so it ends at once with its answer, as a hot restart ends it.
  ready.send(ServiceRegistry.contains<Probe>());
  Isolate.exit();
}
