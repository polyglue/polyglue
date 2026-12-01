import 'dart:ffi';
import 'dart:io';

import 'package:flutter/services.dart';
import 'package:polyglue_generated_playback/polyglue_generated_playback.dart';

typedef _SetNative = Uint32 Function();
typedef _SetDart = int Function();

final class AudioSession {
  static const _androidLifecycle = MethodChannel('polyglue.example/audio-lifecycle');

  AudioSession._(this._bindings, this._player);

  factory AudioSession.open() {
    final library = DynamicLibrary.open(Platform.isAndroid ? 'libplayback.so' : '@rpath/playback.framework/playback');
    final setPlayer = library.lookupFunction<_SetNative, _SetDart>('flutter_audio_set');
    final bindings = NativeBindings.attach(library);
    try {
      final status = setPlayer();
      if (status != 0) {
        throw PolyGlueError(PolyGlueStatus.of(status));
      }

      return AudioSession._(bindings, bindings.services.get<AudioPlayer>());
    } catch (_) {
      bindings.close();
      rethrow;
    }
  }

  final NativeBindings _bindings;
  final AudioPlayer _player;
  Future<void>? _shutdown;

  Future<void> play(Uri source) => _player.play(source.toString());

  Future<void> pause() => _player.pause();

  Future<void> close() => _shutdown ??= _close();

  Future<void> _close() async {
    _bindings.services.clear<AudioPlayer>();
    await _bindings.services.close();
    if (Platform.isAndroid) {
      await _androidLifecycle.invokeMethod<void>('close');
    }

    final deadline = Stopwatch()..start();
    while (true) {
      try {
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
