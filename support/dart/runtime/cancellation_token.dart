part of 'cancellation.dart';

/// Observes cooperative cancellation without the right to cancel.
///
/// Create one with [CancellationSource.token]. The collector releases a token once nothing refers to it, and [release] releases it at once. A call that takes a token keeps it until the call returns, and an async operation keeps observing it until it ends.
final class CancellationToken implements Finalizable {
  CancellationToken._(this._natives, this._handle) {
    _natives.tokenFinalizer.attach(this, _handle.cast(), detach: this);
  }

  /// Retains the token native code lends in the words of a call, so a Dart implementation keeps observing it after the call returns. Generated code calls it.
  factory CancellationToken.received(Pointer<Uint64> words, int offset) {
    final natives = _CancellationNatives.instance;
    final lent = (words + offset).cast<PolyGlueToken>();
    return CancellationToken._(natives, natives.create((token) => natives.retainToken(lent, token)));
  }

  final _CancellationNatives _natives;
  Pointer<PolyGlueToken> _handle;

  /// Whether the source requested cancellation.
  bool get isCancelled {
    final handle = _borrow();
    final requested = _natives.allocate(1).cast<Uint8>();

    if (requested == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    try {
      PolyGlueError.check(_natives.requested(handle, requested));
      return requested.value != 0;
    } finally {
      _natives.free(requested.cast());
    }
  }

  /// Releases this token at once. It never cancels. A second call does nothing, and a later use throws [PolyGlueStatus.staleHandle].
  void release() {
    final handle = _handle;

    if (handle == nullptr) {
      return;
    }

    PolyGlueError.check(_natives.releaseToken(handle));
    _natives.tokenFinalizer.detach(this);
    _natives.free(handle.cast());
    _handle = nullptr;
  }

  /// Copies the token into the words of a call. Generated code calls it while the call holds this token.
  void encode(Pointer<Uint64> words, int offset) {
    final handle = _borrow().cast<Uint64>();

    for (var index = 0; index < 4; ++index) {
      words[offset + index] = handle[index];
    }
  }

  Pointer<PolyGlueToken> _borrow() {
    final handle = _handle;

    if (handle == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.staleHandle);
    }

    return handle;
  }
}
