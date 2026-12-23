import 'dart:isolate';

import 'package:conformance_pairs/conformance_pairs.dart';

/// An isolate that plays a part of a host through an attachment of its own, which closes with it.
final class HostIsolate {
  HostIsolate._(this._stop, this._ended);

  final SendPort _stop;
  final Future<void> _ended;

  /// Starts the part in a new isolate and completes once it is ready. A part returns the check it runs before the isolate ends, or null.
  static Future<HostIsolate> start(void Function()? Function() part) async {
    final ready = ReceivePort();
    final ended = _launch(part, ready.sendPort);
    // An isolate that fails ends before it answers, and its failure arrives here.
    final stop = await Future.any([ready.first, ended]);
    return HostIsolate._(stop as SendPort, ended);
  }

  /// Closes the attachment of the isolate and waits for its end.
  Future<void> stop() {
    _stop.send(null);
    return _ended;
  }

  static Future<void> _launch(void Function()? Function() part, SendPort ready) => Isolate.run(() => _serve(part, ready));

  static Future<void> _serve(void Function()? Function() part, SendPort ready) async {
    final check = part();
    final stop = ReceivePort();
    ready.send(stop.sendPort);
    await stop.first;
    check?.call();
    await PolyGlue.close();
  }
}
