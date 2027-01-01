import 'dart:ffi';
import 'dart:typed_data';

import '../bridge/stream_output.dart';
import '../bridge/ticket.dart';
import '../polyglue_error.dart';
import '../polyglue_status.dart';
import 'native_host.dart';

/// The producer of a native stream. The attachment of the isolate owns it until the stream ends.
final class NativeStreamOutput implements StreamOutput {
  NativeStreamOutput(this._host, this._producer, this.source, this._key);

  final NativeHost _host;
  final Pointer<Void> _producer;
  final int _key;
  int _demand = 0;

  @override
  final Ticket source;

  @override
  void watch(void Function() ready) => _demand = _host.watching(ready, (key) => _host.functions.watchDemand(_producer, key));

  @override
  bool offer(Uint8List bytes) => _host.memory.lending(bytes, (data) => _host.checking((details) => _host.functions.offer(_host.attachment, _producer, data, bytes.length, details), waiting: true) != PolyGlueStatus.notReady.code);

  @override
  void finish([PolyGlueError? failure]) {
    _host.unwatch(_key);
    _host.unwatch(_demand);
    final memory = _host.memory;
    final details = failure?.details;
    memory.texting(details?.operation ?? '', (operation) => memory.texting(details?.phase ?? '', (phase) => memory.texting(details?.message ?? '', (message) => _host.functions.finish(_host.attachment, _producer, failure?.status.code ?? 0, operation, phase, message))));
  }
}
