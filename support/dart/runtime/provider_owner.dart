part of 'dart_bridge.dart';

final class ProviderOwner {
  ProviderOwner._(this._bridge, this._token, this._borrowed);

  final DartBridge _bridge;
  final bool _borrowed;
  Pointer<PolyGlueToken> _token;
  int _borrows = 0;
  bool _closing = false;

  R _borrow<R>(R Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>) use) {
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

  // Gives up the token without releasing it, because native code now owns the reference.
  Pointer<PolyGlueToken> _detach() {
    final token = _token;
    if (token == nullptr || _closing || _borrows != 0) {
      throw const PolyGlueError(PolyGlueStatus.staleHandle);
    }

    _token = nullptr;
    return token;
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
      // A borrowed lease belongs to the native caller, which revokes it, so only the copy of its token is freed.
      if (!_borrowed) {
        PolyGlueError.check(_bridge._release(token));
      }

      _bridge._free(token.cast());
      _bridge._owners--;
      _token = nullptr;
    } finally {
      _closing = false;
    }
  }
}
