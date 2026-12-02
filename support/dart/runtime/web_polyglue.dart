import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'polyglue_binary.dart';
import 'polyglue_error.dart';
import 'web_bridge.dart';

/// The app binary of the page. Await [load] once when the app starts, before any other PolyGlue call.
abstract final class PolyGlue {
  static Future<void>? _loading;
  static Uri? _location;
  static WebBridge? _bridge;
  static bool _closed = false;

  /// Loads the app binary through the generated JavaScript module in the same folder. A relative [wasm] location resolves against the page, and the default is the binary next to the page.
  ///
  /// Loading the same binary again returns the same future, and another location fails with `invalidState`. A failed load leaves nothing behind, so the app can show the failure and call it again.
  static Future<void> load({Uri? wasm}) {
    final location = Uri.base.resolveUri(wasm ?? Uri.parse('$polyglueBinary.wasm'));
    final loading = _loading;

    if (loading != null) {
      if (location != _location) {
        return Future.error(PolyGlueError(PolyGlueStatus.invalidState, PolyGlueErrorDetails('', 'load', 'PolyGlue is already loaded from $_location')));
      }

      return loading;
    }

    _location = location;
    return _loading = _open(location);
  }

  /// The bridge a module calls through. A call before [load] finishes names the module whose call came too early.
  static WebBridge bridge(String module) {
    if (_closed) {
      throw const PolyGlueError(PolyGlueStatus.closedContext);
    }

    final bridge = _bridge;

    if (bridge == null) {
      throw PolyGlueError(PolyGlueStatus.notReady, PolyGlueErrorDetails('', 'call', 'PolyGlue is not loaded. Call await PolyGlue.load() before using module $module'));
    }

    return bridge;
  }

  /// JavaScript releases the Dart implementations it holds when each call returns, so there is nothing left to wait for.
  static Future<void> drainCallbacks() async {}

  /// Clears the services Dart set. A later call fails with `closedContext`, as on native platforms.
  static Future<void> close() async {
    _bridge?.closeServices();
    _closed = true;
  }

  static Future<void> _open(Uri location) async {
    try {
      final host = await _import(location.resolve('support/wasm/dart-web.mjs'));
      final module = await _import(location.resolve('$polyglueScript.mjs'));
      final bridge = WebBridge(host.callMethod<JSObject>('dartWebHost'.toJS, module));
      await bridge.callAsync(bridge.token('PolyGlue'), 'load', [location.toString().toJS]);
      _bridge = bridge;
    } catch (_) {
      _loading = null;
      _location = null;
      rethrow;
    }
  }

  static Future<JSObject> _import(Uri url) async {
    try {
      return await importModule(url.toString().toJS).toDart;
    } on Object catch (error) {
      throw PolyGlueError(PolyGlueStatus.missingBinary, PolyGlueErrorDetails(polyglueBinary, 'load', 'PolyGlue could not load $url: $error'));
    }
  }
}
