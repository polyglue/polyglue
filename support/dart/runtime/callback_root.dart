part of 'dart_bridge.dart';

final class _CallbackRoot {
  _CallbackRoot(this.invoke, [this.start, this.target]);

  final DartDispatch invoke;
  final DartStart? start;

  // The Dart object native code reaches through this root, or the creation of a named class, so a reference that comes back to its isolate returns that object.
  final Object? target;
  final released = Completer<void>();
}
