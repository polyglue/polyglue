import 'dart:async';
import 'dart:js_interop';
import 'dart:typed_data';

import '../bridge/bridge.dart';
import '../bridge/failure.dart';
import '../polyglue_error.dart';
import 'page_completion.dart';
import 'page_handlers.dart';
import 'settled.dart';
import 'web_completion.dart';
import 'web_host.dart';

/// What native code calls in Dart on the web. Each answer carries a failure as a value.
abstract final class WebHandlers {
  static final page = PageHandlers(call: _call.toJS, drop: _drop.toJS, create: _create.toJS);

  static Settled<JSAny?> _call(int key, int method, JSUint8Array arguments, JSFunction? submit, PageCompletion? completion) => _settling(() {
    final bridge = Bridge.current;
    final object = bridge.object(key);
    final block = arguments.toDart;

    if (completion != null) {
      unawaited(object.start(method, block, WebCompletion(bridge, completion)));
    } else {
      object.call(method, block, (Uint8List bytes) => WebHost.settle(submit!.callAsFunction(null, bytes.toJS) as Settled<JSAny?>));
    }
  });

  static void _drop(int key) => Bridge.current.drop(key);

  static Settled<JSAny?> _create(String service, String implementation) => _settling(() => (Bridge.current.host as WebHost).create(service, implementation));

  static Settled<JSAny?> _settling(void Function() run) {
    try {
      run();
      return Settled.success(ok: true);
    } catch (error) {
      final PolyGlueError(:status, :details) = Failure.of(error);
      return Settled.failure(ok: false, status: status.code, operation: details!.operation, phase: details.phase, message: details.message);
    }
  }
}
