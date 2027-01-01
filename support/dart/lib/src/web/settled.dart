import 'dart:js_interop';

/// What a function of the page host answers: a value, or a failure in the terms of the C ABI. No exception crosses between the two languages.
extension type Settled<T extends JSAny?>._(JSObject _) implements JSObject {
  external factory Settled.success({bool ok});
  external factory Settled.failure({bool ok, int status, String operation, String phase, String message});

  external bool get ok;
  external T get value;
  external int get status;
  external String? get operation;
  external String? get phase;
  external String? get message;
}
