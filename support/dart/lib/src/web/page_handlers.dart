import 'dart:js_interop';

/// The functions of Dart that the page host calls.
extension type PageHandlers._(JSObject _) implements JSObject {
  external factory PageHandlers({JSFunction call, JSFunction drop, JSFunction create});
}
