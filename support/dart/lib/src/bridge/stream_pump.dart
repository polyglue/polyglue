import 'dart:async';

import '../codecs/codec.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import 'bridge.dart';
import 'reader.dart';
import 'stream_end.dart';
import 'ticket.dart';
import 'watched.dart';

/// Reads a native stream as a Dart stream with one listener. It asks for an item only after the previous one was delivered, a paused listener stops it and a cancelled one stops the producer. A source nobody listens to leaves with the collector.
final class StreamPump<T> implements StreamEnd {
  StreamPump(this._bridge, this._source, this._item) {
    _controller = StreamController<T>(onListen: _listen, onResume: _pump, onCancel: _cancel);
  }

  static const _closed = PolyGlueError(PolyGlueStatus.closedContext, PolyGlueErrorDetails('', 'close', 'PolyGlue closed in Dart while the stream was open'));

  final Bridge _bridge;
  final Ticket _source;
  final Codec<T> _item;
  late final StreamController<T> _controller;
  final _retired = Completer<void>();
  Ticket? _subscription;
  bool _requested = false;
  bool _watching = false;
  bool _scheduled = false;
  bool _finished = false;

  Stream<T> get stream => _controller.stream;

  void _listen() {
    try {
      _subscription = Bridge.current.host.subscribe(_source);
      _bridge.track(this);
    } catch (error, stack) {
      _finish(error, stack);
      return;
    }

    _pump();
  }

  // Takes at most one item. The next one waits for another turn of the event loop, where a listener that paused is seen and a producer that is always ready lets the isolate do other work.
  void _pump() {
    final subscription = _subscription;

    if (_finished || _watching || _scheduled || _controller.isPaused || subscription == null) {
      return;
    }

    try {
      if (!_requested) {
        _bridge.host.request(subscription, 1);
        _requested = true;
      }

      final event = _finished ? null : _bridge.host.next(subscription, (bytes) => Reader.decode(_bridge, bytes, _item));

      // The adapter of an item may close PolyGlue, which already ended this stream.
      if (_finished) {
        return;
      }

      switch (event) {
        case null:
          _watch(subscription);
        case (done: true, item: _):
          _finish();
        case (done: false, :final item):
          _requested = false;
          _controller.add(item as T);
          _schedule();
      }
    } catch (error, stack) {
      if (!_finished) {
        _finish(error, stack);
      }
    }
  }

  void _schedule() {
    _scheduled = true;

    Timer.run(() {
      _scheduled = false;
      _pump();
    });
  }

  void _watch(Ticket subscription) {
    _bridge.host.watch(Watched.item, subscription, () {
      _watching = false;

      // A cancelled subscription retires its watch, and it is released only then.
      if (_finished) {
        _release();
      } else {
        _pump();
      }
    });
    _watching = true;
  }

  // A listener that stops early cancels the subscription, so the producer stops offering items.
  void _cancel() {
    if (_finished) {
      return;
    }

    _finished = true;
    _stop();
  }

  @override
  Future<void> close() {
    if (!_finished) {
      _finished = true;
      _controller.addError(_closed);
      unawaited(_controller.close());
      _stop();
    }

    return _retired.future;
  }

  void _stop() {
    final subscription = _subscription;

    try {
      if (subscription != null) {
        _bridge.host.cancel(subscription);
      }
    } finally {
      _releaseIdle();
    }
  }

  void _finish([Object? error, StackTrace? stack]) {
    _finished = true;
    _releaseIdle();

    if (error != null) {
      _controller.addError(error, stack);
    }

    unawaited(_controller.close());
  }

  void _releaseIdle() {
    if (!_watching) {
      _release();
    }
  }

  void _release() {
    _source.release();
    _subscription?.release();
    _bridge.forget(this);

    if (!_retired.isCompleted) {
      _retired.complete();
    }
  }
}
