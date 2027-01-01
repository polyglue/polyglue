import 'dart:js_interop';

import 'page_handlers.dart';
import 'page_host.dart';
import 'settled.dart';

/// The script dart-web.mjs of the support folder.
extension type PageModule(JSObject _) implements JSObject {
  external JSPromise<Settled<PageHost>> openDartHost(PageHandlers handlers, String wasm);
}
