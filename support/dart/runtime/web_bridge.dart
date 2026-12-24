import 'dart:async';
import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'polyglue_error.dart';
import 'web_stream_reader.dart';

/// The generated JavaScript module that Dart Web reaches the app binary through, with the calls that settle every JavaScript failure into a result.
final class WebBridge {
  WebBridge(JSObject host) : module = host.getProperty<JSObject>('module'.toJS), _calls = host.getProperty<JSObject>('calls'.toJS);

  final JSObject module;
  final JSObject _calls;
  final _clears = <String, JSFunction>{};
  final _observers = <StreamController<void>, JSObject>{};

  // The native streams Dart reads and the Dart streams native code reads. Closing ends both.
  final _readers = <WebStreamReader<Object?>>{};
  final _iterators = <StreamIterator<Object?>>{};
  bool _open = true;

  /// The service registry of the JavaScript module, shared with every JavaScript caller of the same WASM instance.
  JSObject get services => module.getProperty<JSObject>('ServiceRegistry'.toJS);

  /// Declares how Dart creates the class the IDL names for [service], the first time native code calls its empty slot. The creator reports a failure as its text, so no Dart exception crosses into JavaScript.
  void declareCreator(String service, void Function() create) {
    JSString? run() {
      try {
        create();
        return null;
      } catch (error) {
        return '$error'.toJS;
      }
    }

    _calls.callMethod<JSAny?>('declareCreator'.toJS, service.toJS, run.toJS);
  }

  /// Sets a Dart implementation in the service slot of the interface [name] and keeps how to clear it for [close].
  void setService(String name, JSObject implementation) {
    _clears[name] = settle(_calls.callMethod<JSObject>('setService'.toJS, token(name), implementation)) as JSFunction;
  }

  /// Observes the service slot of the interface [name], from when listening starts until it is cancelled or [close] ends it.
  Stream<void> observeService(String name) {
    final service = token(name);
    late final StreamController<void> controller;
    controller = StreamController<void>(
      onListen: () {
        try {
          _observers[controller] = call(services, 'observe', [service, (() => controller.add(null)).toJS]) as JSObject;
          controller.add(null);
        } catch (error, trace) {
          controller.addError(error, trace);
          unawaited(controller.close());
        }
      },
      onCancel: () => _stopObserving(controller),
    );
    return controller.stream;
  }

  void _stopObserving(StreamController<void> controller) {
    final observation = _observers.remove(controller);

    if (observation != null) {
      call(observation, 'close', []);
    }
  }

  /// Clears the services that still hold what Dart set, ends its observations and open streams and refuses every later call in either direction, as closing a native isolate does. A service another language has replaced keeps that implementation.
  void close() {
    for (final clear in _clears.values) {
      invoke(clear, []);
    }

    _clears.clear();

    for (final controller in _observers.keys.toList()) {
      _stopObserving(controller);
      // A paused listener receives the end only when it resumes, so closing never waits for it.
      unawaited(controller.close());
    }

    _open = false;

    for (final reader in _readers.toList()) {
      reader.end(const PolyGlueError(PolyGlueStatus.closedContext, PolyGlueErrorDetails('', 'close', 'PolyGlue closed in Dart while the stream was open')));
    }

    // A step that waits for the next item ends when its iterator is cancelled, and it fails because Dart is closed.
    for (final iterator in _iterators.toList()) {
      unawaited(iterator.cancel());
    }

    _iterators.clear();
  }

  /// Keeps a reader until its stream ends, so [close] can end it.
  void track(WebStreamReader<Object?> reader) => _readers.add(reader);

  void forget(WebStreamReader<Object?> reader) => _readers.remove(reader);

  /// Fails once Dart is closed. Every call Dart makes and every call that reaches a Dart implementation passes it first.
  void ensureOpen() {
    if (!_open) {
      throw const PolyGlueError(PolyGlueStatus.closedContext);
    }
  }

  /// The exported object of an interface: its static operations and the service token JavaScript passes to its services.
  JSObject token(String name) => module.getProperty<JSObject>(name.toJS);

  /// Reads one property of a JavaScript value the bundle returned.
  JSAny? field(JSObject value, String name) => value.getProperty<JSAny?>(name.toJS);

  /// A plain JavaScript object, such as the options of a record or a Dart implementation with one function per method.
  JSObject options(Map<String, JSAny?> values) {
    final object = JSObject();

    for (final entry in values.entries) {
      object.setProperty(entry.key.toJS, entry.value);
    }

    return object;
  }

  JSAny? call(JSObject target, String method, List<JSAny?> arguments) {
    ensureOpen();
    return settle(_calls.callMethod<JSObject>('call'.toJS, target, method.toJS, arguments.toJS));
  }

  /// Releases a JavaScript reference, which stays possible after Dart is closed.
  void release(JSObject target) => settle(_calls.callMethod<JSObject>('call'.toJS, target, 'release'.toJS, <JSAny?>[].toJS));

  /// The view of a reference as a derived interface when its implementation advertises it, or null.
  JSObject? cast(String name, JSObject value) => call(token(name), 'cast', [value]) as JSObject?;

  /// Calls a JavaScript function, such as a native callback a Dart implementation received, with its failure as a PolyGlueError.
  JSAny? invoke(JSFunction function, List<JSAny?> arguments) {
    ensureOpen();
    return settle(_calls.callMethod<JSObject>('invoke'.toJS, function, arguments.toJS));
  }

  /// Reads a property whose getter may fail, with the failure as its PolyGlueError.
  JSAny? property(JSObject target, String name) => settle(_calls.callMethod<JSObject>('property'.toJS, target, name.toJS));

  /// Calls an async operation and converts its result. The Dart future never completes with a JavaScript object, because Dart marks the class of such an object, and the generated classes are frozen.
  Future<T> callAsync<T>(JSObject target, String method, List<JSAny?> arguments, T Function(JSAny? value) convert) async {
    ensureOpen();
    final envelope = await _calls.callMethod<JSPromise<JSObject>>('callAsync'.toJS, target, method.toJS, arguments.toJS).toDart;
    return convert(settle(envelope));
  }

  JSObject construct(String name, List<JSAny?> arguments) => settle(_calls.callMethod<JSObject>('construct'.toJS, module, name.toJS, arguments.toJS)) as JSObject;

  /// JavaScript keeps 64-bit values as BigInt, which crosses as decimal text so no value passes through a 53-bit Number.
  JSAny bigint(BigInt value) => _calls.callMethod<JSAny>('bigint'.toJS, value.toString().toJS);

  BigInt dartBigInt(JSAny? value) => BigInt.parse(_calls.callMethod<JSString>('text'.toJS, value).toDart);

  /// A list of 64-bit values crosses as a BigInt64Array or BigUint64Array, built from the decimal text of each value. A typed array would wrap a value out of range, so it is rejected first.
  JSAny bigints(List<BigInt> values, bool signed) {
    final low = signed ? -(BigInt.one << 63) : BigInt.zero;
    final high = signed ? (BigInt.one << 63) - BigInt.one : (BigInt.one << 64) - BigInt.one;

    if (values.any((value) => value < low || value > high)) {
      throw const PolyGlueError(PolyGlueStatus.invalidArgument);
    }

    return _calls.callMethod<JSAny>('bigints'.toJS, <JSAny?>[for (final value in values) value.toString().toJS].toJS, signed.toJS);
  }

  /// A set crosses as a JavaScript Set built from its items.
  JSAny set(JSArray<JSAny?> items) => _calls.callMethod<JSAny>('set'.toJS, items);

  /// A map crosses as a JavaScript Map built from its keys and values in turn.
  JSAny map(JSArray<JSAny?> pairs) => _calls.callMethod<JSAny>('map'.toJS, pairs);

  /// The items of a JavaScript Set, in its order.
  List<JSAny?> items(JSAny? set) => _calls.callMethod<JSArray<JSAny?>>('items'.toJS, set).toDart;

  /// The keys and values of a JavaScript Map, in its order.
  List<(JSAny?, JSAny?)> entries(JSAny? map) => [for (final entry in _calls.callMethod<JSArray<JSArray<JSAny?>>>('items'.toJS, map).toDart) (entry.toDart[0], entry.toDart[1])];

  List<BigInt> dartBigInts(JSAny? values) => [for (final text in _calls.callMethod<JSArray<JSString>>('texts'.toJS, values).toDart) BigInt.parse(text.toDart)];

  /// Reports a Dart implementation's failure to the JavaScript bridge, so the caller receives its status and details.
  Never fail(Object error) {
    final failure = _failure(error);
    final details = failure.details;
    _calls.callMethod<JSAny?>('fail'.toJS, failure.status.name.toJS, details?.operation.toJS, details?.phase.toJS, details?.message.toJS);
    throw StateError('The JavaScript bridge did not raise the failure');
  }

  /// Reads the AsyncIterable a call returned as a Dart stream. A paused listener stops reading, a cancelled listener cancels the native stream, and a failed stream ends with its PolyGlueError.
  Stream<T> stream<T>(JSAny? iterable, T Function(JSAny? item) convert) => WebStreamReader<T>(this, _calls, iterable, convert).stream;

  /// Offers the stream a Dart implementation returns as a JavaScript AsyncIterable. Each step waits for one item, so the Dart stream pauses with its native reader, an early end cancels it, and a failure ends the native stream with its PolyGlue status.
  JSObject iterable<T>(Stream<T> stream, JSAny? Function(T item) convert) {
    final iterator = StreamIterator(stream);
    _iterators.add(iterator);

    JSAny? answer(bool more) {
      ensureOpen();

      if (!more) {
        _iterators.remove(iterator);
      }

      return <JSAny?>[more.toJS, more ? convert(iterator.current) : null].toJS;
    }

    JSPromise<JSAny?> pull() => serve(iterator.moveNext, answer);
    JSPromise<JSAny?> stop() {
      _iterators.remove(iterator);
      return _settled(iterator.cancel, (_) => null);
    }

    return _calls.callMethod<JSObject>('iterable'.toJS, pull.toJS, stop.toJS);
  }

  /// Runs an async operation of a Dart implementation for the JavaScript bridge. The promise resolves with the converted result, or rejects with the PolyGlue failure, and any other error fails as providerFailed.
  JSPromise<JSAny?> serve<T>(Future<T> Function() start, JSAny? Function(T value) convert) {
    Future<T> admitted() {
      ensureOpen();
      return start();
    }

    return _settled(admitted, convert);
  }

  JSPromise<JSAny?> _settled<T>(Future<T> Function() start, JSAny? Function(T value) convert) {
    void run(JSFunction resolve, JSFunction reject) {
      final settled = Future<T>.sync(start).then<void>((value) => resolve.callAsFunction(null, convert(value)));
      settled.catchError((Object error) => reject.callAsFunction(null, _rejection(error)));
    }

    return JSPromise<JSAny?>(run.toJS);
  }

  JSObject _rejection(Object error) {
    final failure = _failure(error);
    final details = failure.details;
    return _calls.callMethod<JSObject>('rejection'.toJS, failure.status.name.toJS, details?.operation.toJS, details?.phase.toJS, details?.message.toJS);
  }

  // Any other error of a Dart implementation is the provider failing, and its text reaches the caller as on native platforms.
  static PolyGlueError _failure(Object error) => error is PolyGlueError ? error : PolyGlueError(PolyGlueStatus.providerFailed, PolyGlueErrorDetails('', 'provider', '$error'));

  /// Reads the result a JavaScript call settled into, or throws its failure as a PolyGlueError.
  JSAny? settle(JSObject envelope) {
    if (envelope.getProperty<JSBoolean>('ok'.toJS).toDart) {
      return envelope.getProperty<JSAny?>('value'.toJS);
    }

    final status = envelope.getProperty<JSString>('status'.toJS).toDart;
    final details = envelope.getProperty<JSObject?>('details'.toJS);
    throw PolyGlueError(_status(status), details == null ? null : _details(details));
  }

  static PolyGlueStatus _status(String name) => PolyGlueStatus.values.asNameMap()[name] ?? PolyGlueStatus.internalError;

  static PolyGlueErrorDetails _details(JSObject details) {
    final operation = details.getProperty<JSString>('operation'.toJS).toDart;
    final phase = details.getProperty<JSString>('phase'.toJS).toDart;
    final message = details.getProperty<JSString>('message'.toJS).toDart;
    return PolyGlueErrorDetails(operation, phase, message);
  }
}
