import 'dart:ffi';
import 'dart:io';

import 'package:playback/playback.dart';

typedef _SetNative = Uint32 Function();
typedef _SetDart = int Function();

/// The Dart layer of the three-layer sample. It replaces the C++ and platform layers in the playback owner slot.
final class DartPlaybackOwner implements PlaybackOwner {
  @override
  String owner() => 'dart';
}

/// Reaches the C entry points that set the C++ layer and the platform layer in the playback owner slot.
final class OwnerLayers {
  OwnerLayers._(this._setCpp, this._setPlatform);

  factory OwnerLayers.open() {
    final library = PolyGlue.library;
    final setCpp = library.lookupFunction<_SetNative, _SetDart>('flutter_owner_set_cpp');
    final setPlatform = library.lookupFunction<_SetNative, _SetDart>('flutter_owner_set_platform');
    return OwnerLayers._(setCpp, setPlatform);
  }

  final _SetDart _setCpp;
  final _SetDart _setPlatform;

  /// The name the platform layer reports on this host.
  String get platform => Platform.isAndroid ? 'kotlin' : 'swift';

  void setCpp() => PolyGlueError.check(_setCpp());

  void setPlatform() => PolyGlueError.check(_setPlatform());
}
