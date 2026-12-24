import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'polyglue_binary.dart';
import 'polyglue_error.dart';
import 'web_bridge.dart';

/// The app binary of the page. Await [load] once when the app starts, before any other PolyGlue call.
abstract final class PolyGlue {
  static Future<void>? _loading;
  static Uri? _location;
  static Map<String, WebBridge>? _bridges;
  static bool _closed = false;

  /// Loads the app binary through the generated JavaScript modules in the same folder, one for each Dart Web module of the app. A relative [wasm] location resolves against the page, and the default is the binary next to the page.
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
    final bridge = _loaded('module $module')[module];

    if (bridge == null) {
      throw PolyGlueError(PolyGlueStatus.notReady, PolyGlueErrorDetails('', 'call', 'The PolyGlue support of this app does not serve module $module. Generate every Dart Web module of the app from one project file'));
    }

    return bridge;
  }

  /// The bridge a support class such as PolyGlueData calls through. Every generated JavaScript module exports the support classes, so any of them serves it.
  static WebBridge supportBridge(String name) => _loaded(name).values.first;

  static Map<String, WebBridge> _loaded(String user) {
    if (_closed) {
      throw const PolyGlueError(PolyGlueStatus.closedContext);
    }

    final bridges = _bridges;

    if (bridges == null) {
      throw PolyGlueError(PolyGlueStatus.notReady, PolyGlueErrorDetails('', 'call', 'PolyGlue is not loaded. Call await PolyGlue.load() before using $user'));
    }

    return bridges;
  }

  /// Clears the services Dart set, ends its observations and every reference it holds. A later call fails with `closedContext`, as on native platforms, and so does a call that reaches a Dart implementation. JavaScript and native code keep working.
  static Future<void> close() async {
    for (final bridge in _bridges?.values ?? const <WebBridge>[]) {
      bridge.close();
    }

    _closed = true;
  }

  static Future<void> _open(Uri location) async {
    try {
      final host = await _import(location.resolve('support/wasm/dart-web.mjs'));
      final bridges = <String, WebBridge>{};

      for (final MapEntry(key: module, value: script) in polyglueScripts.entries) {
        final scriptModule = await _import(location.resolve('$script.mjs'));
        bridges[module] = WebBridge(host.callMethod<JSObject>('dartWebHost'.toJS, scriptModule));
      }

      // The modules share one runtime, so loading the binary through any of them loads it for all.
      final first = bridges.values.first;
      await first.callAsync(first.token('PolyGlue'), 'load', [location.toString().toJS], (_) {});
      _bridges = bridges;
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
