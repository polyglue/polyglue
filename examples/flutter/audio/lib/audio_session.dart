import 'dart:ffi';
import 'dart:io';

import 'package:flutter/services.dart';
import 'package:playback_flutter/playback_flutter.dart';

typedef _SetNative = Uint32 Function();
typedef _SetDart = int Function();

final class AudioSession {
  static const _androidLifecycle = MethodChannel('polyglue.example/audio-lifecycle');

  AudioSession._(this._player);

  factory AudioSession.open() {
    final library = PolyGlue.library;
    final setPlayer = library.lookupFunction<_SetNative, _SetDart>('flutter_audio_set');
    PolyGlueError.check(setPlayer());
    return AudioSession._(ServiceRegistry.get<AudioPlayer>());
  }

  final AudioPlayer _player;
  Future<void>? _shutdown;

  Future<void> play(Uri source) => _player.play(source.toString());

  Future<void> pause() => _player.pause();

  Future<void> close() => _shutdown ??= _close();

  Future<void> _close() async {
    ServiceRegistry.clear<AudioPlayer>();
    if (Platform.isAndroid) {
      await _androidLifecycle.invokeMethod<void>('close');
    }
  }
}
