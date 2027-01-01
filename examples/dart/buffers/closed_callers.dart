import 'package:darkroom/darkroom.dart';

/// Closing Dart ends every reference the isolate still holds, so none of them reaches C++ again. It runs in an isolate of its own, which stays closed after it.
final class ClosedCallers {
  ClosedCallers._(this._darkroom, this._service, this._scale, this._weak, this._unread, this._late);

  final Darkroom _darkroom;
  final Darkroom _service;
  final Weigh _scale;
  final PolyGlueWeakRef<Darkroom> _weak;
  final Stream<PolyGlueWeakRef<Darkroom>> _unread;
  final Stream<PolyGlueWeakRef<Darkroom>> _late;

  static Future<void> verify() async {
    final darkroom = Darkroom.create();
    final weak = PolyGlueWeakRef(darkroom);
    final crowd = Crowd([weak], const {}, Result.failure('empty'));
    final callers = ClosedCallers._(darkroom, ServiceRegistry.get(darkroomService), await darkroom.scaleBy(2), weak, darkroom.members(crowd), darkroom.members(crowd));

    if (darkroom.blank(4).size != 4 || callers._scale(3) != 6 || !_locks(weak)) {
      throw StateError('Every reference works while Dart is attached');
    }

    // Closing starts at once and releases the references in a later turn, so these calls run while the attachment closes.
    final closing = PolyGlue.close();
    await callers._refuse(PolyGlueStatus.closedAttachment, callers._unread);
    await closing.timeout(const Duration(seconds: 10));
    await callers._refuse(PolyGlueStatus.closedContext, callers._late);
    print('References of a closed Dart passed');
  }

  // Releases the strong reference at once, so closing frees the darkroom before the stream nobody read, and its destructor waits for the thread that sends to that stream.
  static bool _locks(PolyGlueWeakRef<Darkroom> weak) {
    final locked = weak.lock();

    if (locked == null) {
      return false;
    }

    PolyGlue.release(locked);
    return true;
  }

  // Every call starts in the turn of the caller, before anything is awaited.
  Future<void> _refuse(PolyGlueStatus expected, Stream<PolyGlueWeakRef<Darkroom>> stream) async {
    _expect(expected, 'A proxy', () => _darkroom.blank(4));
    _expect(expected, 'A service', () => _service.blank(4));
    _expect(expected, 'A callback', () => _scale(3));
    _expect(expected, 'A weak reference', _weak.lock);
    _expect(expected, 'A new weak reference', () => PolyGlueWeakRef(_darkroom));
    final started = _awaited(expected, 'An async call', _darkroom.scaleBy(2));
    final read = _awaited(expected, 'An unread stream', stream.first);
    await started;
    await read;
  }

  static void _expect(PolyGlueStatus expected, String what, Object? Function() call) {
    var status = PolyGlueStatus.ok;

    try {
      call();
    } on PolyGlueError catch (error) {
      status = error.status;
    }

    _report(expected, what, status);
  }

  static Future<void> _awaited(PolyGlueStatus expected, String what, Future<Object?> pending) async {
    var status = PolyGlueStatus.ok;

    try {
      await pending;
    } on PolyGlueError catch (error) {
      status = error.status;
    }

    _report(expected, what, status);
  }

  static void _report(PolyGlueStatus expected, String what, PolyGlueStatus status) {
    if (status != expected) {
      throw StateError('$what of a closing or closed Dart ends with ${expected.name}: ${status.name}');
    }
  }
}
