import 'dart:js_interop';
import 'dart:typed_data';

import '../bridge/bridge.dart';
import '../bridge/completion.dart';
import '../polyglue_error.dart';
import 'page_completion.dart';
import 'web_host.dart';

/// Ends a call that native code made to an async Dart implementation. The call counts as work of Dart until then.
final class WebCompletion implements Completion {
  WebCompletion(this._bridge, this._completion) {
    _bridge.enter();
  }

  final Bridge _bridge;
  final PageCompletion _completion;

  @override
  void complete(Uint8List? bytes) {
    WebHost.settle(_completion.complete(bytes?.toJS));
    _end();
  }

  // A caller that cancelled takes no failure any more.
  @override
  void fail(PolyGlueError failure) {
    _completion.fail(failure.status.code, failure.details?.message ?? '');
    _end();
  }

  // Nobody waits for the call any more, so a failure here has no one to reach.
  void _end() {
    _bridge.leave();
    _completion.end();
  }
}
