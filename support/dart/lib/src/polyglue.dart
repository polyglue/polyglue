import 'bridge/bridge.dart';
import 'bridge/proxy.dart';
import 'native/platform.dart' if (dart.library.js_interop) 'web/platform.dart';

/// The app binary that every module of the app is compiled into.
abstract final class PolyGlue {
  /// Opens the app binary. On native platforms the first call opens it as well, so this only shows a missing binary early. On the web, await it once when the app starts. A [wasm] location resolves against the page, and only the web takes one.
  static Future<void> load({Uri? wasm}) => Platform.load(wasm);

  /// Releases an object of another language at once, instead of when the collector finds it unused. Call it only for something heavy, such as a camera, a file or a connection. A second call does nothing, and a later call through the object fails with a stale handle.
  static void release(Object reference) => Proxy.of(reference).release();

  /// Clears the services this isolate set, releases what it holds of other languages and waits until they released its objects. A later call fails with `closedContext`.
  static Future<void> close() => Bridge.close();
}
