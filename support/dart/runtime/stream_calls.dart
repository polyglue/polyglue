part of 'dart_bridge.dart';

typedef _StreamTakeNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<Uint32>, Pointer<NativeFunction<_MaterializeNative>>, Pointer<Pointer<Void>>);
typedef _StreamTakeDart = int Function(Pointer<PolyGlueToken>, Pointer<Uint32>, Pointer<NativeFunction<_MaterializeNative>>, Pointer<Pointer<Void>>);
typedef _StreamCancelNative = Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _StreamCancelDart = int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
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
    source._hold();
    final pump = _StreamPump<T>(this, take, decode);
    pump.controller = StreamController<T>(onListen: () => pump.listen(source), onResume: pump.pump, onCancel: pump.cancel);
    return pump.controller.stream;
  }
}

// Owns a stream source until a listener subscribes to it. The bridge's stream finalizer releases a source the collector drops first.
final class _StreamSource implements _OpenReference {
  _StreamSource._(this._bridge, this._token) {
    _bridge._streamFinalizer.attach(this, _token.cast(), detach: this);
    _bridge._openReferences.add(this);
  }

  final DartBridge _bridge;
  Pointer<PolyGlueToken> _token;

  // A source this isolate cannot hold is released, which stops its producer.
  void _hold() {
    final status = _bridge.hold(_token);

    if (status != 0) {
      release();
      throw PolyGlueError(PolyGlueStatus.of(status));
    }
  }

  Pointer<PolyGlueToken> _take() {
    final token = _token;
    if (token == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.staleHandle);
    }

    _token = nullptr;
    _bridge._streamFinalizer.detach(this);
    return token;
  }

  @override
  bool get _isOpen => _token != nullptr;

  @override
  void release() {
    if (!_isOpen) {
      return;
    }

    final token = _take();

    try {
      PolyGlueError.check(_bridge._releaseStream(token));
    } finally {
      _bridge._free(token.cast());
    }
  }
}

// Moves the items of one subscription into the controller on the isolate, watching the subscription whenever no event is ready.
final class _StreamPump<T> implements Finalizable {
  _StreamPump(this._bridge, this._take, this._decode);

  final DartBridge _bridge;
  final _StreamTakeDart _take;
  final T Function(Pointer<Uint64>, DartByteValues) _decode;
  late final StreamController<T> controller;
  Pointer<PolyGlueToken> _subscription = nullptr;
  final _retired = Completer<void>();
  bool _requested = false;
  bool _watching = false;
  bool _scheduled = false;
  bool _finished = false;

  void listen(_StreamSource source) {
    try {
      _bridge._ensureOpen();
      final token = source._take();

      try {
        _subscription = _bridge._newToken((output) => _bridge._subscribeStream(_bridge._attachment, token, output));
      } finally {
        _bridge._free(token.cast());
      }

      _bridge._streamFinalizer.attach(this, _subscription.cast(), detach: this);
      _bridge._pumps.add(this);
    } catch (error, stack) {
      _finish(error, stack);
      return;
    }

    pump();
  }

  // Takes at most one item. The controller delivers it after this turn, so the next one waits for another turn of the event loop, where a listener that paused is seen and a producer that is always ready lets the isolate do other work.
  void pump() {
    if (_finished || _watching || _scheduled || controller.isPaused) {
      return;
    }

    try {
      if (!_requested) {
        PolyGlueError.check(_bridge._requestStream(_bridge._attachment, _subscription, 1));
        _requested = true;
      }

      if (_next()) {
        _schedule();
      }
    } catch (error, stack) {
      _finish(error, stack);
    }
  }

  void _schedule() {
    _scheduled = true;

    Timer.run(() {
      _scheduled = false;
      pump();
    });
  }

  // Takes one event and returns whether it was an item. Without a ready event a watch wakes the pump.
  bool _next() {
    // The kind and status of the event, then the details of a failed end.
    final event = _bridge._allocateBytes(16).cast<Uint32>();
    final details = (event + 2).cast<Pointer<Void>>();
    details.value = nullptr;
    final reader = _ValueReader<T>(_bridge, _decode);

    try {
      final status = _take(_subscription, event, reader.function, details);

      // An adapter that converts the item may close PolyGlue, which already ended this stream.
      if (_finished) {
        return false;
      }

      reader.rethrowFailure();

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
        return false;
      }

      if (event[0] != _streamItem) {
        throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
      }

      _requested = false;
      controller.add(reader.value);
      return true;
    } finally {
      reader.close();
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

    final cancelled = _bridge._cancelStream(_bridge._attachment, _subscription);

    if (!_watching) {
      _releaseSubscription();
    }

    PolyGlueError.check(cancelled);
  }

  // Ends the stream when the isolate closes PolyGlue, and completes once the subscription and its watch have gone. A paused listener receives the error when it resumes.
  Future<void> close() async {
    if (!_finished) {
      _finished = true;
      PolyGlueError.check(_bridge._cancelStream(_bridge._attachment, _subscription));
      controller.addError(_bridge._closedStream());
      unawaited(controller.close());

      if (!_watching) {
        _releaseSubscription();
      }
    }

    await _retired.future;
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
    _bridge._streamFinalizer.detach(this);
    _bridge._pumps.remove(this);
    _retired.complete();

    try {
      PolyGlueError.check(_bridge._releaseStream(subscription));
    } finally {
      _bridge._free(subscription.cast());
    }
  }
}
