part of 'dart_bridge.dart';

final class ProviderOwner {
  ProviderOwner._(this._bridge, this._context, this._token);

  final DartBridge _bridge;
  final NativeContext _context;
  Pointer<PolyGlueToken> _token;
  int _borrows = 0;
  bool _closing = false;

  R withNativeOwner<R>(R Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>) use) {
    final token = _token;
    if (token == nullptr || _closing) {
      throw const PolyGlueError(PolyGlueStatus.staleHandle);
    }

    _borrows++;
    try {
      final result = use(_bridge._attachment, token);
      if (result is Future) {
        throw ArgumentError('Native owner access must be synchronous');
      }
      return result;
    } finally {
      _borrows--;
    }
  }

  void close() {
    final token = _token;
    if (token == nullptr || _closing) {
      return;
    }

    if (_borrows != 0) {
      throw const PolyGlueError(PolyGlueStatus.invalidState);
    }

    _closing = true;
    try {
      PolyGlueError.check(_bridge._release(token));
      _bridge._free(token.cast());
      _bridge._owners--;
      _token = nullptr;
    } finally {
      _closing = false;
    }
  }
}
