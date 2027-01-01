import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'package:conformance_pairs/conformance_pairs.dart';

import 'src/dart_host.dart';

/// Offers a Dart host to the JavaScript runner of the page, which calls each action with the name of a host.
@JSExport()
final class WebHost {
  WebHost._(this._host);

  final DartHost _host;
  final _misses = <String, void Function()>{};

  /// Loads the app binary that the page already runs and hands the host to the runner.
  static Future<void> offer(String name) async {
    await PolyGlue.load(wasm: Uri.parse('/generated/native/pairs.wasm'));
    globalContext.callMethod('offerPairsHost'.toJS, name.toJS, createJSInteropWrapper(WebHost._(DartHost(name))));
  }

  void join() => _host.join();

  JSPromise verify(String provider) => _host.verify(provider).toJS;

  void attach() => _host.attach();

  void meet(String provider) => _misses[provider] = _host.meet(provider);

  void miss(String provider) => _misses.remove(provider)!();

  JSPromise detach() => PolyGlue.close().toJS;
}
