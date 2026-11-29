part of 'dart_bridge.dart';

final class _CallbackRoot {
  _CallbackRoot(this.invoke);

  final DartDispatch invoke;
  final released = Completer<void>();
}
