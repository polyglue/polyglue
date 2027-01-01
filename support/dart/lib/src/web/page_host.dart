import 'dart:js_interop';

import 'page_block.dart';
import 'page_copies.dart';
import 'page_item.dart';
import 'page_stream.dart';
import 'settled.dart';

/// The functions that the support for JavaScript gives Dart. A token is a copy of its 32 bytes.
extension type PageHost._(JSObject _) implements JSObject {
  external Settled<JSAny?> checkContract(String prefix, String digest);

  @JS('call')
  external Settled<PageBlock> invoke(String name, JSUint8Array? self, JSUint8Array arguments);

  external Settled<JSUint8Array> start(String name, JSUint8Array? self, JSUint8Array arguments);
  external Settled<PageBlock?> take(JSUint8Array operation, bool valued);
  external Settled<JSUint8Array> implement(String name, int key);
  external Settled<JSNumber> keyOf(JSUint8Array identity);
  external Settled<JSNumber> identify(String prefix, JSUint8Array owner);
  external Settled<JSUint8Array> retain(String kind, JSUint8Array token);
  external Settled<JSAny?> release(String kind, JSUint8Array token);
  external Settled<JSAny?> hold(JSUint8Array token);
  external Settled<JSUint8Array> weaken(JSUint8Array owner);
  external Settled<JSUint8Array?> upgrade(JSUint8Array weak);
  external Settled<JSBoolean> supports(String prefix, JSUint8Array owner);
  external Settled<JSAny?> watch(String kind, JSUint8Array token, JSFunction ready);
  external Settled<JSUint8Array> subscribe(JSUint8Array source);
  external Settled<JSAny?> request(JSUint8Array subscription, int count);
  external Settled<PageItem> next(JSUint8Array subscription);
  external Settled<JSAny?> cancelStream(JSUint8Array subscription);
  external Settled<PageStream> createStream(int capacity);
  external Settled<JSBoolean> offer(JSUint8Array producer, JSUint8Array bytes);
  external Settled<JSAny?> endStream(JSUint8Array producer);
  external Settled<JSAny?> failStream(JSUint8Array producer, int status, String operation, String phase, String message);
  external Settled<JSAny?> setService(String prefix, JSUint8Array owner);
  external Settled<JSUint8Array> getService(String prefix);
  external Settled<JSAny?> clearService(String prefix);
  external Settled<JSBoolean> containsService(String prefix);
  external Settled<JSUint8Array> allocateData(int size);
  external Settled<JSUint8Array> copyData(JSUint8Array bytes);
  external Settled<JSNumber> dataSize(JSUint8Array data);
  external Settled<JSUint8Array> sliceData(JSUint8Array data, int offset, int length);
  external Settled<JSUint8Array> readData(JSUint8Array data);
  external Settled<JSAny?> writeData(JSUint8Array data, int offset, JSUint8Array bytes);
  external Settled<PageCopies> dataCopyCount();
  external Settled<JSAny?> borrowData(JSUint8Array data, bool writable, JSFunction use);
  external Settled<JSUint8Array> lendData(JSUint8Array view, bool writable);
  external Settled<JSAny?> revokeData(JSUint8Array data);
  external Settled<JSAny?> close();
}
