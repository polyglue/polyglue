import 'dart:js_interop';

import 'settled.dart';

/// The right to end one async call that native code made to Dart.
extension type PageCompletion._(JSObject _) implements JSObject {
  external Settled<JSAny?> complete(JSUint8Array? bytes);
  external Settled<JSAny?> fail(int status, String message);
  external Settled<JSAny?> end();
}
