import 'dart:ffi';
import 'dart:io';

import 'package:polyglue_generated_playback/polyglue_generated_playback.dart';

typedef _SetNative = Uint32 Function();
typedef _SetDart = int Function();

/// The Dart layer of the three-layer sample. It replaces the C++ and platform layers in the playback owner slot.
final class DartPlaybackOwner implements PlaybackOwner {
  @override
  String owner() => 'dart';
}

/// Reaches the C entry points that set the C++ layer and the platform layer in the playback owner slot.
final class OwnerLayers {
  OwnerLayers._(this.library, this._setCpp, this._setPlatform);

  factory OwnerLayers.open() {
    final library = DynamicLibrary.open(Platform.isAndroid ? 'libplayback.so' : '@rpath/playback.framework/playback');
    final setCpp = library.lookupFunction<_SetNative, _SetDart>('flutter_owner_set_cpp');
    final setPlatform = library.lookupFunction<_SetNative, _SetDart>('flutter_owner_set_platform');
    return OwnerLayers._(library, setCpp, setPlatform);
  }

  final DynamicLibrary library;
  final _SetDart _setCpp;
  final _SetDart _setPlatform;

  /// The name the platform layer reports on this host.
  String get platform => Platform.isAndroid ? 'kotlin' : 'swift';

  void setCpp() => PolyGlueError.check(_setCpp());

  void setPlatform() => PolyGlueError.check(_setPlatform());
}
