import 'dart:js_interop';

import 'page_block.dart';

/// The next item of a stream. Nothing is there yet while it is pending, and no item means the end.
extension type PageItem._(JSObject _) implements JSObject {
  external bool get pending;
  external PageBlock? get item;
}
