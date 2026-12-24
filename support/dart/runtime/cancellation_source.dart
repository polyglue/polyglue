part of 'cancellation.dart';

/// Owns the right to request cancellation for the operations that observe its tokens.
///
/// Cancelling is sticky and one-way. The collector releases a source once nothing refers to it, and [release] releases it at once. Releasing never cancels, and its tokens keep observing after it is released.
final class CancellationSource implements Finalizable {
  /// Creates a source that has not been cancelled.
  factory CancellationSource() {
    final natives = _CancellationNatives.instance;
    return CancellationSource._(natives, natives.create(natives.createSource));
  }

  CancellationSource._(this._natives, this._handle) {
    _natives.sourceFinalizer.attach(this, _handle.cast(), detach: this);
  }

  final _CancellationNatives _natives;
  Pointer<PolyGlueToken> _handle;

  /// A new token that observes this source. The collector releases it once nothing refers to it.
  CancellationToken token() {
    final source = _borrow();
    return CancellationToken._(_natives, _natives.create((token) => _natives.sourceToken(source, token)));
  }

  /// Requests cancellation once. Later calls change nothing. Native observers run before this returns, and they may call Dart.
  void cancel() {
    PolyGlueError.check(_natives.requestSource(PolyGlue.attachment, _borrow()));
  }

  /// Releases the source at once without cancelling. A second call does nothing, and a later use throws [PolyGlueStatus.staleHandle].
  void release() {
    final handle = _handle;

    if (handle == nullptr) {
      return;
    }

    PolyGlueError.check(_natives.releaseSource(handle));
    _natives.sourceFinalizer.detach(this);
    _natives.free(handle.cast());
    _handle = nullptr;
  }

  Pointer<PolyGlueToken> _borrow() {
    final handle = _handle;

    if (handle == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.staleHandle);
    }

    return handle;
  }
}
