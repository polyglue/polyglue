import 'dart:ffi';
import 'dart:typed_data';

import '../bridge/completion.dart';
import '../polyglue_error.dart';
import 'native_host.dart';

/// Ends a call that native code queued for a Dart implementation. The call counts as work of the isolate until then.
final class NativeCompletion implements Completion {
  NativeCompletion(this._host, this._job) {
    _host.bridge.enter();
  }

  final NativeHost _host;
  final Pointer<Void> _job;

  @override
  void complete(Uint8List? bytes) {
    if (bytes == null) {
      _host.checking((details) => _host.functions.complete(_host.attachment, _job, nullptr, 0, details));
    } else {
      _host.memory.lending(bytes, (data) => _host.checking((details) => _host.functions.complete(_host.attachment, _job, data, bytes.length, details)));
    }

    _host.bridge.leave();
  }

  @override
  void fail(PolyGlueError failure) {
    _host.bridge.leave();
    _host.memory.texting(failure.details?.message ?? '', (message) => _host.functions.fail(_host.attachment, _job, failure.status.code, message));
  }
}
