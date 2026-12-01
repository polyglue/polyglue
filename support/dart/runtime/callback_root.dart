part of 'dart_bridge.dart';

final class _CallbackRoot {
  _CallbackRoot(this.invoke, [this.start]);

  final DartDispatch invoke;
  final DartStart? start;
  final released = Completer<void>();
}
