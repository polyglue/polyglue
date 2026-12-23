part of 'dart_bridge.dart';

// The native references an isolate still owns, so closing releases them. A reference can own a native object that holds a Dart callback, and an isolate that only waits may never collect it. Weak references leave the collector free to drop them earlier.
final class _OpenReferences {
  static const _firstLimit = 64;

  var _references = <WeakReference<_OpenReference>>[];
  int _limit = _firstLimit;

  // Forgets the released and collected references whenever the list doubles, so adding one stays cheap.
  void add(_OpenReference reference) {
    if (_references.length >= _limit) {
      _references.removeWhere((entry) => !(entry.target?._isOpen ?? false));
      _limit = max(_firstLimit, _references.length * 2);
    }

    _references.add(WeakReference(reference));
  }

  // A native destructor can call a Dart implementation, which can receive new references, so the list is taken first.
  void release() {
    final references = _references;
    _references = [];
    _limit = _firstLimit;

    for (final entry in references) {
      entry.target?.release();
    }
  }
}
