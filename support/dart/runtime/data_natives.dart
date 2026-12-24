part of 'polyglue_data.dart';

typedef _AllocateNative = Uint32 Function(Uint64, Pointer<PolyGlueToken>);
typedef _AllocateDart = int Function(int, Pointer<PolyGlueToken>);
typedef _CopyNative = Uint32 Function(Pointer<Uint8>, Uint64, Pointer<PolyGlueToken>);
typedef _CopyDart = int Function(Pointer<Uint8>, int, Pointer<PolyGlueToken>);
typedef _SizeNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<Uint64>);
typedef _SizeDart = int Function(Pointer<PolyGlueToken>, Pointer<Uint64>);
typedef _SliceNative = Uint32 Function(Pointer<PolyGlueToken>, Uint64, Uint64, Pointer<PolyGlueToken>);
typedef _SliceDart = int Function(Pointer<PolyGlueToken>, int, int, Pointer<PolyGlueToken>);
typedef _ReadNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<Uint8>, Uint64);
typedef _ReadDart = int Function(Pointer<PolyGlueToken>, Pointer<Uint8>, int);
typedef _WriteNative = Uint32 Function(Pointer<PolyGlueToken>, Uint64, Pointer<Uint8>, Uint64);
typedef _WriteDart = int Function(Pointer<PolyGlueToken>, int, Pointer<Uint8>, int);
typedef _RetainNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _RetainDart = int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _CountNative = Void Function(Pointer<Uint64>, Pointer<Uint64>);
typedef _CountDart = void Function(Pointer<Uint64>, Pointer<Uint64>);
typedef _ReleaseNative = Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _ReleaseDart = int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _FinalizeNative = Void Function(Pointer<Void>);

// The native functions of shared buffers, looked up once per isolate from the app binary.
final class _DataNatives {
  _DataNatives(DynamicLibrary library)
    : allocateBytes = library.lookupFunction<Pointer<Void> Function(Size), Pointer<Void> Function(int)>('polyglue_dart_allocate'),
      free = library.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>('polyglue_dart_free'),
      allocate = library.lookupFunction<_AllocateNative, _AllocateDart>('polyglue_dart_data_allocate'),
      copy = library.lookupFunction<_CopyNative, _CopyDart>('polyglue_dart_data_copy'),
      size = library.lookupFunction<_SizeNative, _SizeDart>('polyglue_dart_data_size'),
      slice = library.lookupFunction<_SliceNative, _SliceDart>('polyglue_dart_data_slice'),
      read = library.lookupFunction<_ReadNative, _ReadDart>('polyglue_dart_data_read'),
      write = library.lookupFunction<_WriteNative, _WriteDart>('polyglue_dart_data_write'),
      retain = library.lookupFunction<_RetainNative, _RetainDart>('polyglue_dart_data_retain'),
      copyCount = library.lookupFunction<_CountNative, _CountDart>('polyglue_dart_data_copy_count'),
      release = library.lookupFunction<_ReleaseNative, _ReleaseDart>('polyglue_dart_data_release'),
      finalizer = NativeFinalizer(library.lookup<NativeFunction<_FinalizeNative>>('polyglue_dart_data_finalize')),
      storageFinalizer = NativeFinalizer(library.lookup<NativeFunction<_FinalizeNative>>('polyglue_dart_free'));

  static final _DataNatives instance = _DataNatives(PolyGlue.library);

  final Pointer<Void> Function(int) allocateBytes;
  final void Function(Pointer<Void>) free;
  final _AllocateDart allocate;
  final _CopyDart copy;
  final _SizeDart size;
  final _SliceDart slice;
  final _ReadDart read;
  final _WriteDart write;
  final _RetainDart retain;
  final _CountDart copyCount;
  final _ReleaseDart release;
  final NativeFinalizer finalizer;

  // Frees the token storage of a borrowed reference, which owns no reference to release.
  final NativeFinalizer storageFinalizer;

  // Native storage for a call, which fails when the allocation fails.
  Pointer<Void> storage(int size) {
    final storage = allocateBytes(size == 0 ? 1 : size);

    if (storage == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    return storage;
  }

  // Creates a buffer reference in new token storage, and frees the storage when creation fails.
  PolyGlueData create(int Function(Pointer<PolyGlueToken>) creator) {
    final token = storage(32).cast<PolyGlueToken>();
    final status = creator(token);

    if (status != 0) {
      free(token.cast());
      PolyGlueError.check(status);
    }

    return PolyGlueData._(this, token, false);
  }
}
