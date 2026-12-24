import 'dart:async';
import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'web_bridge.dart';

/// Reads the AsyncIterable a call returned as a Dart stream. It asks for one item at a time while the listener is active, and a cancelled listener ends the native stream at once, even while the next item is still awaited.
final class WebStreamReader<T> {
  WebStreamReader(this._bridge, this._calls, this._iterable, this._convert) {
    _controller = StreamController<T>(sync: true, onListen: _start, onResume: _read, onCancel: _close);
  }

  final WebBridge _bridge;
  final JSObject _calls;
  final JSAny? _iterable;
  final T Function(JSAny? item) _convert;
  late final StreamController<T> _controller;
  JSObject? _iterator;
  bool _reading = false;

  Stream<T> get stream => _controller.stream;

  void _start() {
    try {
      _bridge.ensureOpen();
      _iterator = _bridge.settle(_calls.callMethod<JSObject>('iterate'.toJS, _iterable)) as JSObject;
      _bridge.track(this);
    } catch (error, trace) {
      _fail(error, trace);
      return;
    }

    _read();
  }

  Future<void> _read() async {
    if (_reading) {
      return;
    }

    _reading = true;

    try {
      while (_iterator != null && !_controller.isPaused) {
        await _step();
      }
    } catch (error, trace) {
      // A listener that cancelled receives nothing more, and an item that cannot be converted also ends the native stream.
      if (_iterator != null) {
        unawaited(_close());
        _fail(error, trace);
      }
    } finally {
      _reading = false;
    }
  }

  Future<void> _step() async {
    _bridge.ensureOpen();
    final step = _bridge.settle(await _calls.callMethod<JSPromise<JSObject>>('next'.toJS, _iterator).toDart) as JSObject;

    if (_iterator == null) {
      return;
    }

    if (step.getProperty<JSBoolean>('done'.toJS).toDart) {
      _iterator = null;
      _bridge.forget(this);
      unawaited(_controller.close());
      return;
    }

    _controller.add(_convert(step.getProperty<JSAny?>('value'.toJS)));
  }

  /// Ends the stream with [error] when Dart closes, even while the next item is still awaited. A paused listener receives it when it resumes.
  void end(Object error) {
    unawaited(_close());
    _fail(error, StackTrace.current);
  }

  void _fail(Object error, StackTrace trace) {
    _controller.addError(error, trace);
    unawaited(_controller.close());
  }

  Future<void> _close() async {
    final iterator = _iterator;
    _iterator = null;
    _bridge.forget(this);

    if (iterator != null) {
      await _calls.callMethod<JSPromise<JSAny?>>('close'.toJS, iterator).toDart;
    }
  }
}
