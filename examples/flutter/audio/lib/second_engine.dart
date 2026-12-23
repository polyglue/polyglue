import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';
import 'package:playback_flutter/playback_flutter.dart';

/// The playback owner that the second engine of the app sets.
final class SecondEngineOwner implements PlaybackOwner {
  @override
  String owner() => 'second engine';
}

/// An audio player that plays nothing, which the first engine keeps while the second one ends.
final class SilentPlayer implements AudioPlayer {
  @override
  Future<void> play(String url) async {}

  @override
  Future<void> pause() async {}
}

/// The entry point of the second engine, which sets a service from an isolate of its own and never clears it.
@pragma('vm:entry-point')
void runSecondEngine() {
  WidgetsFlutterBinding.ensureInitialized();
  ServiceRegistry.set<PlaybackOwner>(SecondEngineOwner());
}

/// Asks the platform side of the app to start and end the second engine and to read the playback owner on its main thread.
final class SecondEngine {
  static const _channel = MethodChannel('polyglue.example/engines');

  Future<void> start() => _channel.invokeMethod<bool>('start');

  Future<void> stop() => _channel.invokeMethod<bool>('stop');

  /// The owner the platform layer reaches, or null while no layer set one.
  Future<String?> readOwner() => _channel.invokeMethod<String>('owner');
}
