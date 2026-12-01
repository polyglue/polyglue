import 'dart:ffi';
import 'dart:io';

import 'package:polyglue_generated_player/polyglue_generated_player.dart';

import 'dart_media_player.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

Future<void> waitFor(bool Function() condition, String message) async {
  final deadline = DateTime.now().add(const Duration(seconds: 10));

  while (!condition()) {
    if (DateTime.now().isAfter(deadline)) {
      throw StateError(message);
    }

    await Future<void>.delayed(const Duration(milliseconds: 1));
  }
}

// The C++ core starts with its silent player, and Dart controls and watches it. Then Dart sets its own player, and every Dart caller reaches it.
Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final start = library.lookupFunction<Uint32 Function(), int Function()>('player_fixture_start');
  final nativePosition = library.lookupFunction<Double Function(), double Function()>('player_fixture_position');
  final bindings = NativeBindings.attach(library);
  final services = bindings.services;
  check(start() == 0, 'The C++ core starts');

  var signals = 0;
  final subscription = services.observe<MediaPlayer>().listen((_) => signals++);
  await waitFor(() => signals == 1, 'Observing emits once at the start');

  final player = services.get<MediaPlayer>();
  player.load('file:///music/song.mp3');
  player.play();
  player.seek(42);
  final silent = player.status();
  check(silent.playing && silent.position >= 42 && silent.length == 180, 'Dart controls the C++ silent player');
  await waitFor(() => signals == 4, 'Each change of the C++ player signals Dart');
  check(nativePosition() >= 42, 'C++ reads the position Dart set');

  services.set<MediaPlayer>(DartMediaPlayer(services, 90));
  player.load('file:///music/dart.mp3');
  player.play();
  player.setVolume(0.5);
  final playing = player.status();
  check(playing.url == 'file:///music/dart.mp3' && playing.playing && playing.length == 90 && playing.volume == 0.5, 'Every Dart caller reaches the Dart player');

  player.pause();
  check(!player.status().playing, 'The paused state is visible');
  await waitFor(() => signals >= 9, 'The Dart player signals its changes');

  await subscription.cancel();
  await services.close();
  await bindings.drainCallbacks().timeout(const Duration(seconds: 10));
  bindings.close();
  print('Dart media player passed');
}
