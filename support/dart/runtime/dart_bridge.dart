import 'dart:async';
import 'dart:ffi';

import 'dart_attachment.dart';
import 'pg_token.dart';
import 'polyglue_error.dart';

part 'callback_root.dart';
part 'native_context.dart';
part 'provider_owner.dart';

typedef _InvokeNative = Uint32 Function(Uint32, Uint32, Pointer<Uint64>, Pointer<Uint64>);
typedef _NotifyNative = Void Function(Uint32);
typedef DartDispatch = void Function(int, Pointer<Uint64>, Pointer<Uint64>);
typedef NativeBind = int Function(Pointer<PgToken>, Pointer<PgToken>);

final class DartBridge {
  DartBridge(DynamicLibrary library, List<int> contract) : _library = library {
    final abi = library.lookupFunction<Uint32 Function(), int Function()>('pg_dart_abi');
    if (abi() != 1) {
      throw const PolyGlueError(7);
    }

    final verify = library.lookupFunction<Uint32 Function(Uint64, Uint64, Uint64, Uint64), int Function(int, int, int, int)>('pg_dart_check_contract');
    PolyGlueError.check(verify(contract[0], contract[1], contract[2], contract[3]));

    final tokenSize = library.lookupFunction<Size Function(), int Function()>('pg_dart_token_size');
    _tokenSize = tokenSize();
    _allocate = library.lookupFunction<Pointer<Void> Function(Size), Pointer<Void> Function(int)>('pg_dart_allocate');
    _free = library.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>('pg_dart_free');
    _openContext = library.lookupFunction<Uint32 Function(Pointer<PgToken>), int Function(Pointer<PgToken>)>('pg_dart_context_open');
    _closeContext = library.lookupFunction<Uint32 Function(Pointer<PgToken>), int Function(Pointer<PgToken>)>('pg_dart_context_close');
    _release = library.lookupFunction<Uint32 Function(Pointer<PgToken>), int Function(Pointer<PgToken>)>('pg_dart_provider_release');
    _detach = library.lookupFunction<Uint32 Function(Pointer<DartAttachment>), int Function(Pointer<DartAttachment>)>('pg_dart_detach');
    final attach = library.lookupFunction<Pointer<DartAttachment> Function(Pointer<NativeFunction<_InvokeNative>>, Pointer<NativeFunction<_NotifyNative>>), Pointer<DartAttachment> Function(Pointer<NativeFunction<_InvokeNative>>, Pointer<NativeFunction<_NotifyNative>>)>('pg_dart_attach');

    final invoke = NativeCallable<_InvokeNative>.isolateLocal(_dispatch, exceptionalReturn: 13);
    try {
      final notify = NativeCallable<_NotifyNative>.listener(_onReleased);
      try {
        final attachment = attach(invoke.nativeFunction, notify.nativeFunction);
        if (attachment == nullptr) {
          throw const PolyGlueError(10);
        }

        _attachment = attachment;
        _invoke = invoke;
        _notify = notify;
      } catch (_) {
        notify.close();
        rethrow;
      }
    } catch (_) {
      invoke.close();
      rethrow;
    }
  }

  final DynamicLibrary _library;
  final _roots = <int, _CallbackRoot>{};
  late final int _tokenSize;
  late final Pointer<DartAttachment> _attachment;
  late final NativeCallable<_InvokeNative> _invoke;
  late final NativeCallable<_NotifyNative> _notify;
  late final Pointer<Void> Function(int) _allocate;
  late final void Function(Pointer<Void>) _free;
  late final int Function(Pointer<PgToken>) _openContext;
  late final int Function(Pointer<PgToken>) _closeContext;
  late final int Function(Pointer<PgToken>) _release;
  late final int Function(Pointer<DartAttachment>) _detach;
  int _nextKey = 1;
  int _contexts = 0;
  int _owners = 0;
  bool _closed = false;

  NativeContext openContext() {
    _ensureOpen();
    final token = _newToken(_openContext);
    _contexts++;
    return NativeContext._(this, token);
  }

  ProviderOwner bind(NativeContext context, String symbol, DartDispatch dispatch) {
    if (_nextKey > 0xffffffff) {
      throw const PolyGlueError(10);
    }

    final attach = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PgToken>, Uint32, Pointer<PgToken>), int Function(Pointer<DartAttachment>, Pointer<PgToken>, int, Pointer<PgToken>)>(symbol);
    final key = _nextKey++;
    _roots[key] = _CallbackRoot(dispatch);
    try {
      return bindNative(context, (control, output) => attach(_attachment, control, key, output));
    } catch (_) {
      _onReleased(key);
      rethrow;
    }
  }

  ProviderOwner bindNative(NativeContext context, NativeBind bind) {
    if (!identical(this, context._bridge)) {
      throw const PolyGlueError(3);
    }

    final control = context._token;
    if (control == nullptr || context._busy) {
      throw const PolyGlueError(4);
    }

    context._busy = true;
    try {
      final token = _newToken((output) => bind(control, output));
      return _own(token);
    } finally {
      context._busy = false;
    }
  }

  ProviderOwner retain(ProviderOwner owner, String symbol) {
    _checkOwner(owner);
    final retain = _library.lookupFunction<Uint32 Function(Pointer<PgToken>, Pointer<PgToken>), NativeBind>(symbol);
    final token = owner.withNativeOwner((_, input) => _newToken((output) => retain(input, output)));
    return _own(token);
  }

  R invoke<R>(ProviderOwner owner, String symbol, int inputWidth, int resultWidth, void Function(Pointer<Uint64>) encode, R Function(Pointer<Uint64>) decode) {
    _checkOwner(owner);
    final call = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PgToken>, Pointer<Uint64>, Pointer<Uint64>), int Function(Pointer<DartAttachment>, Pointer<PgToken>, Pointer<Uint64>, Pointer<Uint64>)>(symbol);
    return owner.withNativeOwner((attachment, token) {
      final words = _allocateBytes(8 * (inputWidth + resultWidth + 1)).cast<Uint64>();
      try {
        final output = words + inputWidth;
        encode(words);
        PolyGlueError.check(call(attachment, token, words, output));
        return decode(output);
      } finally {
        _free(words.cast());
      }
    });
  }

  Future<void> drainCallbacks() async {
    await Future.wait(_roots.values.map((root) => root.released.future));
  }

  void close() {
    if (_closed) {
      return;
    }

    if (_contexts != 0 || _owners != 0 || _roots.isNotEmpty) {
      throw const PolyGlueError(11);
    }

    PolyGlueError.check(_detach(_attachment));
    _closed = true;
    _invoke.close();
    _notify.close();
  }

  ProviderOwner _own(Pointer<PgToken> token) {
    _owners++;
    return ProviderOwner._(this, token);
  }

  void _ensureOpen() {
    if (_closed) {
      throw const PolyGlueError(8);
    }
  }

  void _checkOwner(ProviderOwner owner) {
    if (!identical(this, owner._bridge)) {
      throw const PolyGlueError(3);
    }
  }

  Pointer<Void> _allocateBytes(int bytes) {
    final memory = _allocate(bytes);
    if (memory == nullptr) {
      throw const PolyGlueError(10);
    }
    return memory;
  }

  Pointer<PgToken> _newToken(int Function(Pointer<PgToken>) create) {
    final token = _allocateBytes(_tokenSize).cast<PgToken>();
    try {
      PolyGlueError.check(create(token));
      return token;
    } catch (_) {
      _free(token.cast());
      rethrow;
    }
  }

  int _dispatch(int key, int operation, Pointer<Uint64> input, Pointer<Uint64> output) {
    final root = _roots[key];
    if (root == null) {
      return 4;
    }

    try {
      root.invoke(operation, input, output);
      return 0;
    } on PolyGlueError catch (error) {
      return error.status > 0 && error.status <= 13 ? error.status : 13;
    } catch (_) {
      return 13;
    }
  }

  void _onReleased(int key) {
    _roots.remove(key)?.released.complete();
  }
}
