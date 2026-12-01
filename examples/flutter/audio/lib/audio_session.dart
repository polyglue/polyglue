import 'dart:ffi';
import 'dart:io';

import 'package:flutter/services.dart';
import 'package:polyglue_generated_playback/polyglue.dart';

typedef _BindNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _BindDart = int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);

final class AudioSession {
  static const _androidLifecycle = MethodChannel('polyglue.example/audio-lifecycle');

  AudioSession._(this._bindings, this._context, this._owner);

  factory AudioSession.open() {
    final library = DynamicLibrary.open(Platform.isAndroid ? 'libplayback.so' : '@rpath/playback.framework/playback');
    final bind = library.lookupFunction<_BindNative, _BindDart>('polyglue_flutter_audio_bind');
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
  Future<void>? _shutdown;

  Future<void> play(Uri source) => _bindings.connectAudioPlayer(_owner, (player) => player.play(source.toString()));

  Future<void> pause() => _bindings.connectAudioPlayer(_owner, (player) => player.pause());

  Future<void> close() => _shutdown ??= _close();

  Future<void> _close() async {
    _owner.close();
    if (Platform.isAndroid) {
      await _androidLifecycle.invokeMethod<void>('close');
    }

    final deadline = Stopwatch()..start();
    while (true) {
      try {
        _context.close();
        _bindings.close();
        return;
      } on PolyGlueError catch (error) {
        if (error.status != PolyGlueStatus.drainPending || deadline.elapsed > const Duration(seconds: 2)) {
          rethrow;
        }
        await Future<void>.delayed(const Duration(milliseconds: 1));
      }
    }
  }
}
