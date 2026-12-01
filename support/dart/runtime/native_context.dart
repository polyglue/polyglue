part of 'dart_bridge.dart';

final class NativeContext {
  NativeContext._(this._bridge, this._token);

  final DartBridge _bridge;
  Pointer<PolyGlueToken> _token;
  bool _busy = false;

  void close() {
    final token = _token;
    if (token == nullptr) {
      return;
    }

    if (_busy) {
      throw const PolyGlueError(PolyGlueStatus.invalidState);
    }

    _busy = true;
    try {
      PolyGlueError.check(_bridge._closeContext(token));
      _bridge._free(token.cast());
      _bridge._contexts--;
      _token = nullptr;
    } finally {
      _busy = false;
    }
  }
}
