import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'polyglue_error.dart';

/// The generated JavaScript bundle that Dart Web reaches: its module, its loaded bindings and the calls that settle every JavaScript failure into a result.
final class WebBridge {
  WebBridge(JSObject host) : module = host.getProperty<JSObject>('module'.toJS), bindings = host.getProperty<JSObject>('bindings'.toJS), _calls = host.getProperty<JSObject>('calls'.toJS);

  /// The bridge over the host that the page published as the global [name]. A page that has not published it yet fails with `notReady`.
  factory WebBridge.published(String name) {
    final host = globalContext.getProperty<JSObject?>(name.toJS);

    if (host == null) {
      throw const PolyGlueError(PolyGlueStatus.notReady);
    }

    return WebBridge(host);
  }

  final JSObject module;
  final JSObject bindings;
  final JSObject _calls;

  static WebBridge? _current;

  /// The bridge the page attached last, which static operations reach.
  static WebBridge get current {
    final bridge = _current;

    if (bridge == null) {
      throw const PolyGlueError(PolyGlueStatus.notReady);
    }

    return bridge;
  }

  void activate() => _current = this;

  void deactivate() {
    if (identical(_current, this)) {
      _current = null;
    }
  }

  /// The services object of the bindings, shared with every JavaScript caller of the same WASM instance.
  JSObject get services => bindings.getProperty<JSObject>('services'.toJS);

  /// The static operations of an interface.
  JSObject statics(String name) => bindings.getProperty<JSObject>(name.toJS);

  /// The service token of an interface, the same export JavaScript passes to its services.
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

  Future<JSAny?> callAsync(JSObject target, String method, List<JSAny?> arguments) async {
    final envelope = await _calls.callMethod<JSPromise<JSObject>>('callAsync'.toJS, target, method.toJS, arguments.toJS).toDart;
    return _settle(envelope);
  }

  JSObject construct(String name, List<JSAny?> arguments) => _settle(_calls.callMethod<JSObject>('construct'.toJS, module, name.toJS, arguments.toJS)) as JSObject;

  /// JavaScript keeps 64-bit values as BigInt, which crosses as decimal text so no value passes through a 53-bit Number.
  JSAny bigint(BigInt value) => _calls.callMethod<JSAny>('bigint'.toJS, value.toString().toJS);

  BigInt dartBigInt(JSAny? value) => BigInt.parse(_calls.callMethod<JSString>('text'.toJS, value).toDart);

  /// Reports a Dart implementation's failure to the JavaScript bridge, so the caller receives its status and details.
  Never fail(PolyGlueError error) {
    final details = error.details;
    _calls.callMethod<JSAny?>('fail'.toJS, error.status.name.toJS, details?.operation.toJS, details?.phase.toJS, details?.message.toJS);
    throw StateError('The JavaScript bridge did not raise the failure');
  }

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
