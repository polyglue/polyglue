import 'dart:js_interop';

/// A block of values that native code returned. The tokens in it belong to the owner, which is null when nothing needs one.
extension type PageBlock._(JSObject _) implements JSObject {
  external JSUint8Array get bytes;
  external JSUint8Array? get owner;
}
