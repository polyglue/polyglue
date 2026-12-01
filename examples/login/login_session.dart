import 'dart:ffi';

import 'package:polyglue_generated_auth/polyglue_generated_auth.dart';

final class _Worker extends Opaque {}

typedef _StartNative = Uint32 Function(Uint16, Pointer<Pointer<_Worker>>);
typedef _StartDart = int Function(int, Pointer<Pointer<_Worker>>);
typedef _SetNative = Uint32 Function(Pointer<_Worker>);
typedef _SetDart = int Function(Pointer<_Worker>);
typedef _ControlNative = Void Function(Pointer<_Worker>);
typedef _ControlDart = void Function(Pointer<_Worker>);

final class LoginSession implements LoginService {
  LoginSession._(this._bindings, this._service, this._worker, this._drain, this._release);

  factory LoginSession.open(DynamicLibrary library, int port) {
    RangeError.checkValueInInterval(port, 1, 65535, 'port');
    final allocate = library.lookupFunction<Pointer<Void> Function(Size), Pointer<Void> Function(int)>('polyglue_dart_allocate');
    final free = library.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>('polyglue_dart_free');
    final start = library.lookupFunction<_StartNative, _StartDart>('polyglue_login_start_worker');
    final set = library.lookupFunction<_SetNative, _SetDart>('polyglue_login_set_service');
    final drain = library.lookupFunction<_ControlNative, _ControlDart>('polyglue_login_drain');
    final release = library.lookupFunction<_ControlNative, _ControlDart>('polyglue_login_release_worker');
    final slot = allocate(sizeOf<IntPtr>()).cast<Pointer<_Worker>>();
    if (slot == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    try {
      PolyGlueError.check(start(port, slot));
      final worker = slot.value;
      final NativeBindings bindings;
      try {
        bindings = NativeBindings.attach(library);
      } catch (_) {
        release(worker);
        rethrow;
      }

      try {
        PolyGlueError.check(set(worker));
        return LoginSession._(bindings, bindings.services.get<LoginService>(), worker, drain, release);
      } catch (_) {
        bindings.services.clear<LoginService>();
        bindings.close();
        release(worker);
        rethrow;
      }
    } finally {
      free(slot.cast());
    }
  }

  final NativeBindings _bindings;
  final LoginService _service;
  final Pointer<_Worker> _worker;
  final _ControlDart _drain;
  final _ControlDart _release;
  final _active = <Future<Result<Session, LoginError>>>{};
  Future<void>? _shutdown;

  @override
  Future<Result<Session, LoginError>> login(String email, String password) {
    if (_shutdown != null) {
      return Future.error(const PolyGlueError(PolyGlueStatus.staleHandle));
    }

    final call = _service.login(email, password);
    _active.add(call);
    return call.whenComplete(() => _active.remove(call));
  }

  Future<void> close() => _shutdown ??= _close();

  Future<void> _close() async {
    for (final call in _active.toList()) {
      await call.then<void>((_) {}, onError: (Object _, StackTrace _) {});
    }

    _drain(_worker);
    _bindings.services.clear<LoginService>();
    await _bindings.services.close();
    _bindings.close();
    _release(_worker);
  }
}
