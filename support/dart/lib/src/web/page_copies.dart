import 'dart:js_interop';

/// How often shared buffers were copied, and how many bytes.
extension type PageCopies._(JSObject _) implements JSObject {
  external int get copies;
  external int get bytes;
}
