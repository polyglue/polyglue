part of 'polyglue_weak_ref.dart';

typedef _UpgradeNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>, Pointer<Uint32>);
typedef _UpgradeDart = int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>, Pointer<Uint32>);
typedef _RetainNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _RetainDart = int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _ReleaseNative = Uint32 Function(Pointer<PolyGlueToken>);
typedef _ReleaseDart = int Function(Pointer<PolyGlueToken>);
typedef _FinalizeNative = Void Function(Pointer<Void>);

// The native functions of weak references, looked up once per isolate from the app binary.
final class _WeakNatives {
  _WeakNatives(DynamicLibrary library)
    : allocateBytes = library.lookupFunction<Pointer<Void> Function(Size), Pointer<Void> Function(int)>('polyglue_dart_allocate'),
      free = library.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>('polyglue_dart_free'),
      upgrade = library.lookupFunction<_UpgradeNative, _UpgradeDart>('polyglue_dart_weak_upgrade'),
      retain = library.lookupFunction<_RetainNative, _RetainDart>('polyglue_dart_weak_retain'),
      release = library.lookupFunction<_ReleaseNative, _ReleaseDart>('polyglue_dart_weak_release'),
      finalizer = NativeFinalizer(library.lookup<NativeFunction<_FinalizeNative>>('polyglue_dart_weak_finalize'));

  static final _WeakNatives instance = _WeakNatives(PolyGlue.library);

  final Pointer<Void> Function(int) allocateBytes;
  final void Function(Pointer<Void>) free;
  final _UpgradeDart upgrade;
  final _RetainDart retain;
  final _ReleaseDart release;
  final NativeFinalizer finalizer;

  // Native storage for one token, which fails when the allocation fails.
  Pointer<PolyGlueToken> token() {
    final storage = allocateBytes(32);

    if (storage == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    return storage.cast();
  }

  // Owns the weak ticket a native function wrote into new token storage, or frees the storage and throws when the function failed.
  Pointer<PolyGlueToken> take(int Function(Pointer<PolyGlueToken>) creator) {
    final weak = token();
    final status = creator(weak);

    if (status != 0) {
      free(weak.cast());
      PolyGlueError.check(status);
    }

    return weak;
  }
}
