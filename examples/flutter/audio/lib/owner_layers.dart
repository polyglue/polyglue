import 'dart:ffi';
import 'dart:io';

import 'package:playback_flutter/playback_flutter.dart';

import 'owner_providers.dart';

typedef _SetNative = Uint32 Function();
typedef _SetDart = int Function();
typedef _ReadProviders = OwnerProviders Function();

/// The Dart layer of the three-layer sample. It replaces the C++ and platform layers in the playback owner slot.
final class DartPlaybackOwner implements PlaybackOwner {
  @override
  String owner() => 'dart';
}

/// Reaches the C entry points that set the C++ layer and the platform layer in the playback owner slot.
final class OwnerLayers {
  OwnerLayers._(this._setCpp, this._setPlatform, this._readProviders);

  factory OwnerLayers.open() {
    final library = PolyGlue.library;
    final setCpp = library.lookupFunction<_SetNative, _SetDart>('flutter_owner_set_cpp');
    final setPlatform = library.lookupFunction<_SetNative, _SetDart>('flutter_owner_set_platform');
    final readProviders = library.lookupFunction<_ReadProviders, _ReadProviders>('flutter_owner_read_providers');
    return OwnerLayers._(setCpp, setPlatform, readProviders);
  }

  final _SetDart _setCpp;
  final _SetDart _setPlatform;
  final _ReadProviders _readProviders;

  /// The name the platform layer reports on this host.
  String get platform => Platform.isAndroid ? 'kotlin' : 'swift';

  void setCpp() => PolyGlueError.check(_setCpp());

  void setPlatform() => PolyGlueError.check(_setPlatform());

  /// The providers the process runtime holds now, from every layer and every service slot.
  int get liveProviders {
    final read = _readProviders();
    PolyGlueError.check(read.status);
    return read.live;
  }
}
