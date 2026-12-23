part of 'dart_bridge.dart';

typedef _StreamOfferNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<Uint64>, Pointer<PolyGlueByteValues>);
typedef _StreamOfferDart = int Function(Pointer<PolyGlueToken>, Pointer<Uint64>, Pointer<PolyGlueByteValues>);

extension DartStreamProducers on DartBridge {
  /// Writes the source of a new native stream into the result words of a Dart implementation and feeds it from the Dart stream on this isolate. Native code takes over the source. The Dart stream is paused after each item until native code accepts it, and it is cancelled when the reader cancels.
  /// An item that lends references returns how to release them, which runs once native code has copied the item.
  void writeStream<T>(Stream<T> stream, Pointer<Uint64> words, String offerSymbol, int width, bool hasValues, void Function()? Function(T, Pointer<Uint64>, DartByteValues) encode) {
    _ensureOpen();
    final offer = _library.lookupFunction<_StreamOfferNative, _StreamOfferDart>(offerSymbol);
    final producer = _newToken((output) => _createStream(output, words.cast<PolyGlueToken>()));
    _StreamFeed<T>(this, producer, offer, width, hasValues, encode).start(stream);
  }
}

// Offers the items of one Dart stream to its native stream. One item waits at most, and the producer watch wakes the feed when the reader asks for more.
final class _StreamFeed<T> {
  _StreamFeed(this._bridge, this._producer, this._offer, this._width, this._hasValues, this._encode);

  final DartBridge _bridge;
  final Pointer<PolyGlueToken> _producer;
  final _StreamOfferDart _offer;
  final int _width;
  final bool _hasValues;
  final void Function()? Function(T, Pointer<Uint64>, DartByteValues) _encode;
  late final StreamSubscription<T> _subscription;
  late T _pending;
  Object? _refusal;
  bool _holding = false;
  bool _done = false;
  bool _finished = false;

  void start(Stream<T> stream) {
    _subscription = stream.listen(_add, onError: _fail, onDone: _complete, cancelOnError: true);
  }

  void _add(T item) {
    _pending = item;
    _holding = true;
    _subscription.pause();
    _deliver();
  }

  // A stream that ends while an item waits ends only after that item was offered.
  void _complete() {
    _done = true;

    if (!_holding) {
      _finish(PolyGlueStatus.ok.code);
    }
  }

  void _fail(Object error) {
    _finish(error is PolyGlueError ? error.completionCode : PolyGlueStatus.providerFailed.code, error);
  }

  void _deliver() {
    if (_finished) {
      return;
    }

    final status = _offerPending();

    if (status == PolyGlueStatus.notReady.code) {
      _watch();
      return;
    }

    _holding = false;

    // A reader that cancelled, or an item native code refused, stops the Dart stream as well.
    if (status != PolyGlueStatus.ok.code) {
      _finish(status, _refusal);
      return;
    }

    if (_done) {
      _finish(PolyGlueStatus.ok.code);
      return;
    }

    _subscription.resume();
  }

  // An item that cannot be encoded is the producer failing, so it ends the stream as a provider failure with the message of its error.
  int _offerPending() {
    final words = _bridge._allocateBytes(8 * (_width == 0 ? 1 : _width)).cast<Uint64>();

    try {
      return _bridge._withValues(_hasValues ? _width : 0, (values) {
        void Function()? settle;

        try {
          settle = _encode(_pending, words, values);
        } catch (error) {
          _refusal = error;
          return PolyGlueStatus.providerFailed.code;
        }

        try {
          return _offer(_producer, words, values._values);
        } finally {
          settle?.call();
        }
      });
    } finally {
      _bridge._free(words.cast());
    }
  }

  void _watch() {
    final key = _bridge._allocateKey();
    _bridge._operations[key] = _deliver;
    final status = _bridge._watchProducer(_bridge._attachment, _producer, key);

    if (status != PolyGlueStatus.ok.code) {
      _bridge._operations.remove(key);
      _finish(status);
    }
  }

  // A reader that cancelled has already ended the stream, so only the producer's own outcome is reported. A failed producer passes the message of its error to the reader.
  void _finish(int status, [Object? error]) {
    if (_finished) {
      return;
    }

    _finished = true;

    if (!_done) {
      unawaited(_subscription.cancel());
    }

    if (error == null) {
      _bridge._endStream(_producer, status);
    } else {
      _bridge._failStream(_producer, status, error);
    }

    _bridge._releaseStream(_producer);
    _bridge._free(_producer.cast());
  }
}
