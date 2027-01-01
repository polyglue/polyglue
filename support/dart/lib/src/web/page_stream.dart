import 'dart:js_interop';

/// The two ends of a new stream.
extension type PageStream._(JSObject _) implements JSObject {
  external JSUint8Array get producer;
  external JSUint8Array get source;
}
