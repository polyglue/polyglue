part of 'web_cancellation.dart';

/// Owns the right to request cancellation for the operations that observe its tokens.
///
/// On the Web a source is a JavaScript AbortController, and its tokens observe the controller's signal. Cancelling is sticky and one-way. [release] stops later use of the source and never cancels.
final class CancellationSource {
  /// Creates a source that has not been cancelled.
  CancellationSource() : _controller = (globalContext.getProperty<JSFunction>('AbortController'.toJS)).callAsConstructor<JSObject>();

  JSObject? _controller;

  /// A new token that observes this source.
  CancellationToken token() => CancellationToken._(_borrow().getProperty<JSObject>('signal'.toJS));

  /// Requests cancellation once. Later calls change nothing.
  void cancel() {
    _borrow().callMethod<JSAny?>('abort'.toJS);
  }

  /// Releases the source at once without cancelling. A second call does nothing, and a later use throws [PolyGlueStatus.staleHandle].
  void release() {
    _controller = null;
  }

  JSObject _borrow() {
    final controller = _controller;

    if (controller == null) {
      throw const PolyGlueError(PolyGlueStatus.staleHandle);
    }

    return controller;
  }
}
