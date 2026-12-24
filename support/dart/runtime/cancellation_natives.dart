part of 'cancellation.dart';

typedef _HandleNative = Uint32 Function(Pointer<PolyGlueToken>);
typedef _HandleDart = int Function(Pointer<PolyGlueToken>);
typedef _RequestNative = Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _RequestDart = int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _DeriveNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _DeriveDart = int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _RequestedNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<Uint8>);
typedef _RequestedDart = int Function(Pointer<PolyGlueToken>, Pointer<Uint8>);
typedef _FinalizeNative = Void Function(Pointer<Void>);

// The native functions of cancellation sources and tokens, looked up once per isolate from the app binary.
final class _CancellationNatives {
  _CancellationNatives(DynamicLibrary library)
    : allocate = library.lookupFunction<Pointer<Void> Function(Size), Pointer<Void> Function(int)>('polyglue_dart_allocate'),
      free = library.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>('polyglue_dart_free'),
      createSource = library.lookupFunction<_HandleNative, _HandleDart>('polyglue_dart_cancel_source_create'),
      sourceToken = library.lookupFunction<_DeriveNative, _DeriveDart>('polyglue_dart_cancel_source_token'),
      requestSource = library.lookupFunction<_RequestNative, _RequestDart>('polyglue_dart_cancel_source_request'),
      releaseSource = library.lookupFunction<_HandleNative, _HandleDart>('polyglue_dart_cancel_source_release'),
      sourceFinalizer = NativeFinalizer(library.lookup<NativeFunction<_FinalizeNative>>('polyglue_dart_cancel_source_finalize')),
      requested = library.lookupFunction<_RequestedNative, _RequestedDart>('polyglue_dart_cancel_token_requested'),
      retainToken = library.lookupFunction<_DeriveNative, _DeriveDart>('polyglue_dart_cancel_token_retain'),
      releaseToken = library.lookupFunction<_HandleNative, _HandleDart>('polyglue_dart_cancel_token_release'),
      tokenFinalizer = NativeFinalizer(library.lookup<NativeFunction<_FinalizeNative>>('polyglue_dart_cancel_token_finalize'));

  static final _CancellationNatives instance = _CancellationNatives(PolyGlue.library);

  final Pointer<Void> Function(int) allocate;
  final void Function(Pointer<Void>) free;
  final _HandleDart createSource;
  final _DeriveDart sourceToken;
  final _RequestDart requestSource;
  final _HandleDart releaseSource;
  final NativeFinalizer sourceFinalizer;
  final _RequestedDart requested;
  final _DeriveDart retainToken;
  final _HandleDart releaseToken;
  final NativeFinalizer tokenFinalizer;

  // Creates a native handle in new token storage, and frees the storage when creation fails.
  Pointer<PolyGlueToken> create(int Function(Pointer<PolyGlueToken>) creator) {
    final storage = allocate(32);

    if (storage == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    final token = storage.cast<PolyGlueToken>();
    final status = creator(token);

    if (status != 0) {
      free(storage);
      PolyGlueError.check(status);
    }

    return token;
  }
}
