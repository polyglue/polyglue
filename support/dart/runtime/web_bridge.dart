import 'dart:async';
import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'polyglue_error.dart';

/// The generated JavaScript module that Dart Web reaches the app binary through, with the calls that settle every JavaScript failure into a result.
final class WebBridge {
  WebBridge(JSObject host) : module = host.getProperty<JSObject>('module'.toJS), _calls = host.getProperty<JSObject>('calls'.toJS);

  final JSObject module;
  final JSObject _calls;
  final _set = <String>{};
  final _observers = <StreamController<void>, JSObject>{};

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

  /// Sets a Dart implementation in the service slot of the interface [name], so [closeServices] can clear it.
  void setService(String name, JSObject implementation) {
    call(services, 'set', [token(name), implementation]);
    _set.add(name);
  }

  /// Observes the service slot of the interface [name], from when listening starts until it is cancelled or [closeServices] ends it.
  Stream<void> observeService(String name) {
    final service = token(name);
    late final StreamController<void> controller;
    controller = StreamController<void>(
      onListen: () {
        _observers[controller] = call(services, 'observe', [service, (() => controller.add(null)).toJS]) as JSObject;
        controller.add(null);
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

  /// Clears the services Dart set and ends its observations, as closing a native isolate does.
  void closeServices() {
    for (final name in _set) {
      call(services, 'clear', [token(name)]);
    }

    _set.clear();

    for (final controller in _observers.keys.toList()) {
      _stopObserving(controller);
      // A paused listener receives the end only when it resumes, so closing never waits for it.
      unawaited(controller.close());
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

  JSAny? call(JSObject target, String method, List<JSAny?> arguments) => _settle(_calls.callMethod<JSObject>('call'.toJS, target, method.toJS, arguments.toJS));

  /// The view of a reference as a derived interface when its implementation advertises it, or null.
  JSObject? cast(String name, JSObject value) => call(token(name), 'cast', [value]) as JSObject?;

  /// Calls a JavaScript function, such as a native callback a Dart implementation received, with its failure as a PolyGlueError.
  JSAny? invoke(JSFunction function, List<JSAny?> arguments) => _settle(_calls.callMethod<JSObject>('invoke'.toJS, function, arguments.toJS));

  /// Reads a property whose getter may fail, with the failure as its PolyGlueError.
  JSAny? property(JSObject target, String name) => _settle(_calls.callMethod<JSObject>('property'.toJS, target, name.toJS));

  /// Calls an async operation and converts its result. The Dart future never completes with a JavaScript object, because Dart marks the class of such an object, and the generated classes are frozen.
  Future<T> callAsync<T>(JSObject target, String method, List<JSAny?> arguments, T Function(JSAny? value) convert) async {
    final envelope = await _calls.callMethod<JSPromise<JSObject>>('callAsync'.toJS, target, method.toJS, arguments.toJS).toDart;
    return convert(_settle(envelope));
  }

  JSObject construct(String name, List<JSAny?> arguments) => _settle(_calls.callMethod<JSObject>('construct'.toJS, module, name.toJS, arguments.toJS)) as JSObject;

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
  Stream<T> stream<T>(JSAny? iterable, T Function(JSAny? item) convert) async* {
    final iterator = _calls.callMethod<JSObject>('iterate'.toJS, iterable);
    var finished = false;

    try {
      for (;;) {
        final envelope = await _calls.callMethod<JSPromise<JSObject>>('next'.toJS, iterator).toDart;
        final step = _settle(envelope) as JSObject;

        if (step.getProperty<JSBoolean>('done'.toJS).toDart) {
          finished = true;
          return;
        }

        yield convert(step.getProperty<JSAny?>('value'.toJS));
      }
    } catch (_) {
      finished = true;
      rethrow;
    } finally {
      if (!finished) {
        await _calls.callMethod<JSPromise<JSAny?>>('close'.toJS, iterator).toDart;
      }
    }
  }

  /// Offers the stream a Dart implementation returns as a JavaScript AsyncIterable. Each step waits for one item, so the Dart stream pauses with its native reader, an early end cancels it, and a failure ends the native stream with its PolyGlue status.
  JSObject iterable<T>(Stream<T> stream, JSAny? Function(T item) convert) {
    final iterator = StreamIterator(stream);
    JSPromise<JSAny?> pull() => serve(iterator.moveNext, (bool more) => <JSAny?>[more.toJS, more ? convert(iterator.current) : null].toJS);
    JSPromise<JSAny?> stop() => serve(iterator.cancel, (_) => null);
    return _calls.callMethod<JSObject>('iterable'.toJS, pull.toJS, stop.toJS);
  }

  /// Runs an async operation of a Dart implementation for the JavaScript bridge. The promise resolves with the converted result, or rejects with the PolyGlue failure, and any other error fails as providerFailed.
  JSPromise<JSAny?> serve<T>(Future<T> Function() start, JSAny? Function(T value) convert) {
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

  JSAny? _settle(JSObject envelope) {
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
