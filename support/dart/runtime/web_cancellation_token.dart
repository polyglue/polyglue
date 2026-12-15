part of 'web_cancellation.dart';

/// Observes cooperative cancellation without the right to cancel.
///
/// Create one with [CancellationSource.token]. On the Web a token is the AbortSignal of its source, which a call passes to the generated JavaScript bundle. [release] stops later use of the token and never cancels.
final class CancellationToken {
  CancellationToken._(this._signal);

  /// Wraps the AbortSignal the JavaScript bundle passes to a Dart implementation, which keeps observing it after the call returns. Generated code calls it.
  factory CancellationToken.received(JSObject signal) => CancellationToken._(signal);

  JSObject? _signal;

  /// Whether the source requested cancellation.
  bool get isCancelled => _borrow().getProperty<JSBoolean>('aborted'.toJS).toDart;

  /// Releases this token at once. It never cancels. A second call does nothing, and a later use throws [PolyGlueStatus.staleHandle].
  void release() {
    _signal = null;
  }

  /// The AbortSignal the generated JavaScript bundle observes. Generated code passes it while the call holds this token.
  JSObject get abortSignal => _borrow();

  JSObject _borrow() {
    final signal = _signal;

    if (signal == null) {
      throw const PolyGlueError(PolyGlueStatus.staleHandle);
    }

    return signal;
  }
}
