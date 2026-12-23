part of 'dart_bridge.dart';

// Reads the result of an async operation or the item of a stream inside the native call that lends its words. A failed conversion keeps its own error, because the native status alone would lose the message of an adapter.
final class _ValueReader<T> {
  _ValueReader(this._bridge, this._decode);

  final DartBridge _bridge;
  final T Function(Pointer<Uint64>, DartByteValues) _decode;
  late final _callback = NativeCallable<_MaterializeNative>.isolateLocal(_read, exceptionalReturn: 12);
  late T value;
  Object? _error;
  StackTrace _stack = StackTrace.empty;

  Pointer<NativeFunction<_MaterializeNative>> get function => _callback.nativeFunction;

  void rethrowFailure() {
    if (_error case final error?) {
      Error.throwWithStackTrace(error, _stack);
    }
  }

  void close() => _callback.close();

  int _read(Pointer<Uint64> words, Pointer<PolyGlueByteValues> input) {
    final values = DartByteValues._(_bridge, input);

    try {
      value = _decode(words, values);
      return PolyGlueStatus.ok.code;
    } catch (error, stack) {
      _error = error;
      _stack = stack;
      return PolyGlueStatus.conversionFailed.code;
    } finally {
      values._close();
    }
  }
}
