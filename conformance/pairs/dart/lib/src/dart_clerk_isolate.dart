import 'dart:isolate';

import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_clerk.dart';

/// An isolate that puts a clerk in its slot through an attachment of its own, which closes with it.
final class DartClerkIsolate {
  DartClerkIsolate._(this._stop, this._ended);

  final SendPort _stop;
  final Future<void> _ended;

  static Future<DartClerkIsolate> start() async {
    final ready = ReceivePort();
    final ended = _launch(ready.sendPort);
    // An isolate that fails ends before it answers, and its failure arrives here.
    final stop = await Future.any([ready.first, ended]);
    return DartClerkIsolate._(stop as SendPort, ended);
  }

  /// Closes the attachment of the isolate and waits for its end.
  Future<void> stop() {
    _stop.send(null);
    return _ended;
  }

  static Future<void> _launch(SendPort ready) => Isolate.run(() => _serve(ready));

  static Future<void> _serve(SendPort ready) async {
    ServiceRegistry.set<Clerk>(const DartClerk(9));
    final stop = ReceivePort();
    ready.send(stop.sendPort);
    await stop.first;
    await PolyGlue.close();
  }
}
