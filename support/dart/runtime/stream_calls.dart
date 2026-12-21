part of 'dart_bridge.dart';

typedef _StreamTakeNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<Uint32>, Pointer<NativeFunction<_MaterializeNative>>, Pointer<Pointer<Void>>);
typedef _StreamTakeDart = int Function(Pointer<PolyGlueToken>, Pointer<Uint32>, Pointer<NativeFunction<_MaterializeNative>>, Pointer<Pointer<Void>>);
typedef _StreamTicketNative = Uint32 Function(Pointer<PolyGlueToken>);
typedef _StreamTicketDart = int Function(Pointer<PolyGlueToken>);

const _streamItem = 1;
const _streamEnd = 2;

extension DartStreams on DartBridge {
  /// Reads the source of a stream from call words. The stream is single-subscription: listening consumes the source, each item is requested only after the previous one was added, a paused listener stops the requests, and cancelling stops the producer. A stream that is never listened to releases its source when the collector drops it.
  Stream<T> readStream<T>(Pointer<Uint64> words, String takeSymbol, T Function(Pointer<Uint64>, DartByteValues) decode) {
    _ensureOpen();
    final take = _library.lookupFunction<_StreamTakeNative, _StreamTakeDart>(takeSymbol);
    final source = _StreamSource._(this, _copyToken(words));
    final pump = _StreamPump<T>(this, take, decode);
    pump.controller = StreamController<T>(onListen: () => pump.listen(source), onResume: pump.pump, onCancel: pump.cancel);
    return pump.controller.stream;
  }
}

// Owns a stream source until a listener subscribes to it. The bridge's stream finalizer releases a source the collector drops first.
final class _StreamSource implements Finalizable {
  _StreamSource._(this._bridge, this._token) {
    _bridge._streamFinalizer.attach(this, _token.cast(), detach: this);
  }

  final DartBridge _bridge;
  Pointer<PolyGlueToken> _token;

  Pointer<PolyGlueToken> _take() {
    final token = _token;
    if (token == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.staleHandle);
    }

    _token = nullptr;
    _bridge._streamFinalizer.detach(this);
    return token;
  }
}

// Moves the items of one subscription into the controller on the isolate, watching the subscription whenever no event is ready.
final class _StreamPump<T> {
  _StreamPump(this._bridge, this._take, this._decode);

  final DartBridge _bridge;
  final _StreamTakeDart _take;
  final T Function(Pointer<Uint64>, DartByteValues) _decode;
  late final StreamController<T> controller;
  Pointer<PolyGlueToken> _subscription = nullptr;
  bool _requested = false;
  bool _watching = false;
  bool _finished = false;

  void listen(_StreamSource source) {
    final token = source._take();

    try {
      _subscription = _bridge._newToken((output) => _bridge._subscribeStream(token, output));
    } catch (error, stack) {
      _finish(error, stack);
      return;
    } finally {
      _bridge._free(token.cast());
    }

    pump();
  }

  void pump() {
    try {
      while (!_finished && !_watching && !controller.isPaused) {
        if (!_requested) {
          PolyGlueError.check(_bridge._requestStream(_subscription, 1));
          _requested = true;
        }

        if (!_next()) {
          return;
        }
      }
    } catch (error, stack) {
      _finish(error, stack);
    }
  }

  // Takes one event, returning false when the subscription has none ready and a watch will wake the pump.
  bool _next() {
    // The kind and status of the event, then the details of a failed end.
    final event = _bridge._allocateBytes(16).cast<Uint32>();
    final details = (event + 2).cast<Pointer<Void>>();
    details.value = nullptr;
    late T item;

    final materialize = NativeCallable<_MaterializeNative>.isolateLocal((Pointer<Uint64> words, Pointer<PolyGlueByteValues> input) {
      final values = DartByteValues._(_bridge, input);
      try {
        item = _decode(words, values);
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

    try {
      final status = _take(_subscription, event, materialize.nativeFunction, details);

      if (status == PolyGlueStatus.notReady.code) {
        _watch();
        return false;
      }

      PolyGlueError.check(status);

      if (event[1] != PolyGlueStatus.ok.code) {
        throw PolyGlueError(PolyGlueStatus.of(event[1]), _bridge._adoptDetails(details.value));
      }

      if (event[0] == _streamEnd) {
        _finish(null, null);
        return true;
      }

      if (event[0] != _streamItem) {
        throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
      }

      _requested = false;
      controller.add(item);
      return true;
    } finally {
      materialize.close();
      _bridge._free(event.cast());
    }
  }

  void _watch() {
    final key = _bridge._allocateKey();
    _bridge._operations[key] = () {
      _watching = false;

      // A cancelled subscription retires its watch, and the subscription is released only then.
      if (_finished) {
        _releaseSubscription();
        return;
      }

      pump();
    };

    try {
      PolyGlueError.check(_bridge._watchStream(_bridge._attachment, _subscription, key));
      _watching = true;
    } catch (_) {
      _bridge._operations.remove(key);
      rethrow;
    }
  }

  // A listener that stops early cancels the subscription, so the producer stops offering items.
  Future<void> cancel() async {
    if (_finished) {
      return;
    }

    _finished = true;

    if (_subscription == nullptr) {
      return;
    }

    final cancelled = _bridge._cancelStream(_subscription);

    if (!_watching) {
      _releaseSubscription();
    }

    PolyGlueError.check(cancelled);
  }

  void _finish(Object? error, StackTrace? stack) {
    _finished = true;

    // A failed release still ends the stream, and the listener sees the first failure.
    try {
      if (!_watching) {
        _releaseSubscription();
      }
    } catch (releaseError, releaseStack) {
      error ??= releaseError;
      stack ??= releaseStack;
    }

    if (error != null) {
      controller.addError(error, stack);
    }

    unawaited(controller.close());
  }

  void _releaseSubscription() {
    final subscription = _subscription;
    if (subscription == nullptr) {
      return;
    }

    _subscription = nullptr;

    try {
      PolyGlueError.check(_bridge._releaseStream(subscription));
    } finally {
      _bridge._free(subscription.cast());
    }
  }
}
