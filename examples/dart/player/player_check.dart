import 'package:player/player.dart';

import 'dart_media_player.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

// The C++ core starts with its silent player, and Dart controls it. Then Dart sets its own player, and every Dart caller reaches it.
Future<void> main() async {
  PlayerCore.start();

  final player = ServiceRegistry.get(mediaPlayerService);
  player.load('file:///music/song.mp3');
  player.play();
  player.seek(42);
  final silent = player.status();
  check(silent.playing && silent.position >= 42 && silent.length == 180, 'Dart controls the C++ silent player');
  check(PlayerCore.position() >= 42, 'C++ reads the position Dart set');

  ServiceRegistry.set(mediaPlayerService, DartMediaPlayer(90));
  player.load('file:///music/dart.mp3');
  player.play();
  player.setVolume(0.5);
  final playing = player.status();
  check(playing.url == 'file:///music/dart.mp3' && playing.playing && playing.length == 90 && playing.volume == 0.5, 'Every Dart caller reaches the Dart player');

  player.pause();
  check(!player.status().playing, 'The paused state is visible');

  await PolyGlue.close().timeout(const Duration(seconds: 10));
  print('Dart media player passed');
}
