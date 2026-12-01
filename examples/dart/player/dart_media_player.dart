import 'package:polyglue_generated_player/polyglue_generated_player.dart';

/// Keeps time like a real player. A Flutter app would wrap an audio plugin the same way. Dart implementations run on their isolate, so no lock is needed.
final class DartMediaPlayer implements MediaPlayer {
  DartMediaPlayer(this.services, this.mediaLength);

  final ServiceRegistry services;
  final double mediaLength;
  final clock = Stopwatch();
  String? url;
  double offset = 0;
  double volume = 1;

  @override
  void load(String url) {
    this.url = url;
    offset = 0;
    clock.stop();
    clock.reset();
    services.notify<MediaPlayer>();
  }

  @override
  void play() {
    if (url == null) {
      throw const PolyGlueError(PolyGlueStatus.invalidState);
    }

    clock.start();
    services.notify<MediaPlayer>();
  }

  @override
  void pause() {
    clock.stop();
    services.notify<MediaPlayer>();
  }

  @override
  void seek(double position) {
    offset = position.clamp(0, mediaLength).toDouble();
    clock.reset();
    services.notify<MediaPlayer>();
  }

  @override
  void setVolume(double volume) {
    this.volume = volume.clamp(0, 1).toDouble();
    services.notify<MediaPlayer>();
  }

  @override
  PlayerStatus status() {
    final position = (offset + clock.elapsedMicroseconds / 1e6).clamp(0, mediaLength).toDouble();
    return PlayerStatus(clock.isRunning, position, url == null ? 0 : mediaLength, volume, url: url);
  }
}
