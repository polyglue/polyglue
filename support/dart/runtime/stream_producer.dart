part of 'dart_bridge.dart';

// The native producer of one stream a Dart implementation returned. The attachment owns it until the stream ends.
final class _StreamProducer extends Opaque {}

typedef _StreamCreateNative = Uint32 Function(Pointer<DartAttachment>, Uint32, Pointer<Pointer<_StreamProducer>>, Pointer<PolyGlueToken>);
typedef _StreamCreateDart = int Function(Pointer<DartAttachment>, int, Pointer<Pointer<_StreamProducer>>, Pointer<PolyGlueToken>);
typedef _StreamOfferNative = Uint32 Function(Pointer<DartAttachment>, Pointer<_StreamProducer>, Pointer<Uint64>, Pointer<PolyGlueByteValues>);
typedef _StreamOfferDart = int Function(Pointer<DartAttachment>, Pointer<_StreamProducer>, Pointer<Uint64>, Pointer<PolyGlueByteValues>);
typedef _StreamFinishNative = Uint32 Function(Pointer<DartAttachment>, Pointer<_StreamProducer>, Uint32, Pointer<Void>);
typedef _StreamFinishDart = int Function(Pointer<DartAttachment>, Pointer<_StreamProducer>, int, Pointer<Void>);

extension DartStreamProducers on DartBridge {
  /// Writes the source of a new native stream into the result words of a Dart implementation and feeds it from the Dart stream on this isolate. Native code takes over the source. The feed listens to the Dart stream when the reader asks for the first item, pauses it after each item until native code accepts it, and cancels it when the reader leaves.
  /// An item that lends references returns how to release them, which runs once native code has copied the item.
  void writeStream<T>(Stream<T> stream, Pointer<Uint64> words, String offerSymbol, int width, bool hasValues, void Function()? Function(T, Pointer<Uint64>, DartByteValues) encode) {
    _ensureOpen();
    final offer = _library.lookupFunction<_StreamOfferNative, _StreamOfferDart>(offerSymbol);
    _StreamFeed<T>(this, stream, offer, width, hasValues, encode).open(words);
  }
}

// Offers the items of one Dart stream to its native stream. One item waits at most, and the producer watch wakes the feed when the reader asks for more.
final class _StreamFeed<T> {
  _StreamFeed(this._bridge, this._stream, this._offer, this._width, this._hasValues, this._encode);

  final DartBridge _bridge;
  final Stream<T> _stream;
  final _StreamOfferDart _offer;
  final int _width;
  final bool _hasValues;
  final void Function()? Function(T, Pointer<Uint64>, DartByteValues) _encode;
  late final int _key;
  late final Pointer<_StreamProducer> _producer;
  int _demand = 0;
  StreamSubscription<T>? _subscription;
  late T _pending;
  Object? _refusal;
  bool _holding = false;
  bool _done = false;
  bool _finished = false;

  void open(Pointer<Uint64> words) {
    _key = _bridge._allocateKey();
    final output = _bridge._allocateBytes(sizeOf<Pointer<Void>>()).cast<Pointer<_StreamProducer>>();

    try {
      PolyGlueError.check(_bridge._createStream(_bridge._attachment, _key, output, words.cast<PolyGlueToken>()));
      _producer = output.value;
    } finally {
      _bridge._free(output.cast());
    }

    _bridge._feeds[_key] = this;
    _watch(_listen);
  }

  // The reader left, so nothing reads another item and the Dart stream stops.
  void abandon() => _finish(PolyGlueStatus.cancelled.code);

  // The isolate closes PolyGlue, so the reader receives the reason.
  void close() => _finish(PolyGlueStatus.closedContext.code, _bridge._closedStream());

  void _listen() {
    try {
      _subscription = _stream.listen(_add, onError: _fail, onDone: _complete, cancelOnError: true);
    } catch (error) {
      _fail(error);
    }
  }

  void _add(T item) {
    // A stream that ignores its cancellation may still emit.
    if (_finished) {
      return;
    }

    _pending = item;
    _holding = true;
    _subscription!.pause();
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
    final status = _offerPending();

    // The adapter of an item may close PolyGlue, which already ended this stream.
    if (_finished) {
      return;
    }

    if (status == PolyGlueStatus.notReady.code) {
      _watch(_deliver);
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

    _subscription!.resume();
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
          return _finished ? PolyGlueStatus.closedContext.code : _offer(_bridge._attachment, _producer, words, values._values);
        } finally {
          settle?.call();
        }
      });
    } finally {
      _bridge._free(words.cast());
    }
  }

  // Runs the next step once the reader asks for an item.
  void _watch(void Function() next) {
    final key = _bridge._allocateKey();
    final status = _bridge._watchProducer(_producer, key);

    if (status != PolyGlueStatus.ok.code) {
      _finish(status);
      return;
    }

    _demand = key;
    _bridge._operations[key] = next;
  }

  // A reader that cancelled has already ended the stream, so only the producer's own outcome is reported. A failed producer passes the message of its error to the reader.
  void _finish(int status, [Object? error]) {
    if (_finished) {
      return;
    }

    _finished = true;
    _bridge._feeds.remove(_key);
    _bridge._operations.remove(_demand);
    _bridge._finishStream(_bridge._attachment, _producer, status, error == null ? nullptr : _bridge._describeFailure(status, error));

    if (!_done) {
      unawaited(_subscription?.cancel());
    }
  }
}
