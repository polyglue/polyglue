import 'dart:js_interop';

import '../bridge/bridge.dart';
import '../bridge/host.dart';
import '../polyglue_binary.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import 'page_host.dart';
import 'page_module.dart';
import 'web_handlers.dart';
import 'web_host.dart';

/// Loads the app binary of the page, which Dart shares with JavaScript.
abstract final class Platform {
  static Future<void>? _loading;
  static Uri? _location;
  static PageHost? _page;

  /// A failed load leaves nothing behind, so the app can show the failure and load again.
  static Future<void> load(Uri? wasm) {
    final location = Uri.base.resolveUri(wasm ?? Uri.parse('native/$polyglueBinary.wasm'));

    if (_loading case final loading?) {
      return location == _location ? loading : Future.error(_failure(PolyGlueStatus.invalidState, 'load', 'PolyGlue is already loaded from $_location'));
    }

    _location = location;
    return _loading = _open(location);
  }

  static Host open(Bridge bridge) => WebHost(_page ?? (throw _failure(PolyGlueStatus.notReady, 'call', 'PolyGlue is not loaded. Call await PolyGlue.load() before using it')), bridge);

  static Future<void> _open(Uri location) async {
    try {
      final module = await _import(location.resolve('../$polyglueSupport/wasm/dart-web.mjs'));
      _page = WebHost.settle(await module.openDartHost(WebHandlers.page, '$location').toDart);
    } catch (_) {
      _loading = null;
      _location = null;
      rethrow;
    }
  }

  static Future<PageModule> _import(Uri script) async {
    try {
      return PageModule(await importModule('$script'.toJS).toDart);
    } catch (error) {
      throw _failure(PolyGlueStatus.missingBinary, 'load', 'PolyGlue could not load $script: $error');
    }
  }

  static PolyGlueError _failure(PolyGlueStatus status, String phase, String message) => PolyGlueError(status, PolyGlueErrorDetails('', phase, message));
}
