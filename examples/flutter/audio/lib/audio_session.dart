import 'dart:ffi';

import 'package:polyglue_generated_playback/polyglue.dart';

typedef _BindNative = Uint32 Function(Pointer<PgToken>, Pointer<PgToken>);
typedef _BindDart = int Function(Pointer<PgToken>, Pointer<PgToken>);

final class AudioSession {
  AudioSession._(this._bindings, this._context, this._owner);

  factory AudioSession.open() {
    final library = DynamicLibrary.open('@rpath/playback.framework/playback');
    final bind = library.lookupFunction<_BindNative, _BindDart>('pg_flutter_audio_bind');
    final bindings = NativeBindings.attach(library);
    try {
      final context = bindings.openContext();
      try {
        return AudioSession._(bindings, context, bindings.bindNative(context, bind));
      } catch (_) {
        context.close();
        rethrow;
      }
    } catch (_) {
      bindings.close();
      rethrow;
    }
  }

  final NativeBindings _bindings;
  final NativeContext _context;
  final ProviderOwner _owner;

  Future<void> play(Uri source) => _bindings.connectAudioPlayer(_owner, (player) => player.play(source.toString()));

  Future<void> pause() => _bindings.connectAudioPlayer(_owner, (player) => player.pause());

  Future<void> close() async {
    _owner.close();

    final deadline = Stopwatch()..start();
    while (true) {
      try {
        _context.close();
        _bindings.close();
        return;
      } on PolyGlueError catch (error) {
        if (error.status != 11 || deadline.elapsed > const Duration(seconds: 2)) {
          rethrow;
        }
        await Future<void>.delayed(const Duration(milliseconds: 1));
      }
    }
  }
}
