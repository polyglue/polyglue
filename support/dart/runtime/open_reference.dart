part of 'dart_bridge.dart';

// A native reference that Dart owns until it is released, handed to native code or dropped by the collector.
abstract interface class _OpenReference implements Finalizable {
  bool get _isOpen;

  void release();
}
