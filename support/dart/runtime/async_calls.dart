part of 'dart_bridge.dart';

typedef _StartNative = Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<PolyGlueToken>);
typedef _StartDart = int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<PolyGlueToken>);
typedef _MaterializeNative = Uint32 Function(Pointer<Uint64>, Pointer<PolyGlueByteValues>);
typedef _TakeNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<NativeFunction<_MaterializeNative>>, Pointer<Pointer<Void>>);
typedef _TakeDart = int Function(Pointer<PolyGlueToken>, Pointer<NativeFunction<_MaterializeNative>>, Pointer<Pointer<Void>>);

extension DartAsyncCalls on DartBridge {
  Future<R> invokeAsync<R>(ProviderOwner owner, String startSymbol, String takeSymbol, int inputWidth, bool hasInputValues, void Function(Pointer<Uint64>, DartByteValues) encode, R Function(Pointer<Uint64>, DartByteValues) decode) {
    _ensureOpen();
    _checkOwner(owner);

    final start = _library.lookupFunction<_StartNative, _StartDart>(startSymbol);
    final take = _library.lookupFunction<_TakeNative, _TakeDart>(takeSymbol);
    final key = _allocateKey();
    final outcome = Completer<R>();
    late final Pointer<PolyGlueToken> operation;
    _operations[key] = () => _finishAsync(operation, take, decode, outcome);

    try {
      operation = owner._borrow((attachment, provider) {
        final words = _allocateBytes(8 * (inputWidth + 1)).cast<Uint64>();

        try {
          return _withValues(hasInputValues ? inputWidth : 0, (input) {
            encode(words, input);
            return _newToken((pending) => start(attachment, provider, words, input._values, pending));
          });
        } finally {
          _free(words.cast());
        }
      });
    } catch (_) {
      _operations.remove(key);
      rethrow;
    }

    try {
      PolyGlueError.check(_watch(_attachment, operation, key));
    } catch (error, stack) {
      _operations.remove(key);
      try {
        _releaseAsync(operation);
      } catch (cleanupError, cleanupStack) {
        outcome.completeError(cleanupError, cleanupStack);
        return outcome.future;
      }
      outcome.completeError(error, stack);
    }

    return outcome.future;
  }

  void _finishAsync<R>(Pointer<PolyGlueToken> operation, _TakeDart take, R Function(Pointer<Uint64>, DartByteValues) decode, Completer<R> outcome) {
    try {
      late R value;
      try {
        final materialize = NativeCallable<_MaterializeNative>.isolateLocal((Pointer<Uint64> words, Pointer<PolyGlueByteValues> input) {
          final values = DartByteValues._(this, input);
          try {
            value = decode(words, values);
            return 0;
          } on PolyGlueError catch (error) {
            return error.status.code > 0 && error.status.code <= PolyGlueStatus.schedulerRejected.code ? error.status.code : PolyGlueStatus.invalidDescriptor.code;
          } on OutOfMemoryError {
            return 10;
          } catch (_) {
            return 2;
          } finally {
            values._close();
          }
        }, exceptionalReturn: 12);

        // A failed operation carries the details its provider published, which the error adopts.
        final details = _allocateBytes(8).cast<Pointer<Void>>();
        details.value = nullptr;

        try {
          final status = take(operation, materialize.nativeFunction, details);

          if (status != 0) {
            throw PolyGlueError(PolyGlueStatus.of(status), _adoptDetails(details.value));
          }
        } finally {
          materialize.close();
          _free(details.cast());
        }
      } finally {
        _releaseAsync(operation);
      }

      outcome.complete(value);
    } catch (error, stack) {
      outcome.completeError(error, stack);
    }
  }

  void _releaseAsync(Pointer<PolyGlueToken> operation) {
    try {
      PolyGlueError.check(_releaseOperation(operation));
    } finally {
      _free(operation.cast());
    }
  }
}
