import 'dart:async';

import '../codecs/codec.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import 'bridge.dart';
import 'failure.dart';
import 'stream_end.dart';
import 'stream_output.dart';
import 'ticket.dart';
import 'writer.dart';

/// Feeds a native stream from the Dart stream of an implementation. It listens when the reader asks for the first item, pauses the Dart stream until native code accepted each item, and cancels it when the reader leaves.
final class StreamFeed<T> implements StreamEnd {
  StreamFeed(this._bridge, this._stream, this._item) {
    _output = _bridge.host.createStream(_abandon);
    _bridge.track(this);
    _watch(_listen);
  }

  static const _closed = PolyGlueError(PolyGlueStatus.closedContext, PolyGlueErrorDetails('', 'close', 'PolyGlue closed in Dart while the stream was open'));
  static const _cancelled = PolyGlueError(PolyGlueStatus.cancelled);

  final Bridge _bridge;
  final Stream<T> _stream;
  final Codec<T> _item;
  late final StreamOutput _output;
  StreamSubscription<T>? _subscription;
  bool _holding = false;
  bool _done = false;
  bool _finished = false;

  Ticket get source => _output.source;

  // The reader left, so nothing reads another item.
  void _abandon() => _finish(_cancelled);

  @override
  Future<void> close() async => _finish(_closed);

  void _listen() {
    try {
      _subscription = _stream.listen(_add, onError: (Object error) => _finish(Failure.terminal(error)), onDone: _complete, cancelOnError: true);
    } catch (error) {
      _finish(Failure.terminal(error));
    }
  }

  void _add(T item) {
    // A stream that ignores its cancellation may still emit.
    if (_finished) {
      return;
    }

    _holding = true;
    _subscription!.pause();
    _deliver(item);
  }

  // A stream that ends while an item waits ends only after that item was offered.
  void _complete() {
    _done = true;

    if (!_holding) {
      _finish();
    }
  }

  void _deliver(T item) {
    final bool accepted;

    try {
      accepted = Writer.encodeResult(_bridge, _item, item, (bytes) => !_finished && _output.offer(bytes));
    } catch (error) {
      _finish(Failure.terminal(error));
      return;
    }

    // The adapter of an item may close PolyGlue, which already ended this stream.
    if (_finished) {
      return;
    }

    if (!accepted) {
      _watch(() => _deliver(item));
      return;
    }

    _holding = false;

    if (_done) {
      _finish();
    } else {
      _subscription!.resume();
    }
  }

  void _watch(void Function() next) {
    try {
      _output.watch(() => _finished ? null : next());
    } catch (error) {
      _finish(Failure.terminal(error));
    }
  }

  // A reader that cancelled has already ended the stream, so only the outcome of the producer is reported.
  void _finish([PolyGlueError? failure]) {
    if (_finished) {
      return;
    }

    _finished = true;
    _bridge.forget(this);
    _output.finish(failure);

    if (!_done) {
      unawaited(_subscription?.cancel());
    }
  }
}
