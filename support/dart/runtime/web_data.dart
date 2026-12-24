import 'dart:js_interop';
import 'dart:typed_data';

import 'web_bridge.dart';
import 'web_polyglue.dart';

/// Owns one reference to shared native bytes.
///
/// On the Web it is the JavaScript PolyGlueData of the generated bundle, so passing it to a `DataRef`, `DataView` or `MutableDataView` parameter never copies the bytes. The JavaScript collector releases the reference once nothing refers to it, and [release] releases it at once.
final class PolyGlueData {
  PolyGlueData._(this._bridge, this.jsData);

  /// Wraps the JavaScript PolyGlueData a call returned or lent. Generated code calls it.
  factory PolyGlueData.wrap(JSObject data) => PolyGlueData._(_support, data);

  /// New zero-filled storage of the given size, owned by the process runtime.
  factory PolyGlueData.allocate(int size) => PolyGlueData._(_support, _support.call(_class, 'allocate', [size.toJS]) as JSObject);

  /// An explicit snapshot of the bytes. The runtime counts it as one copy.
  factory PolyGlueData.copyOf(Uint8List bytes) => PolyGlueData._(_support, _support.call(_class, 'copyOf', [bytes.toJS]) as JSObject);

  /// The copies the runtime has made since the process started, and their total size in bytes, in that order.
  static (int, int) copyCount() {
    final count = _support.call(_class, 'copyCount', []) as JSObject;
    return ((_support.field(count, 'copies') as JSNumber).toDartInt, (_support.field(count, 'bytes') as JSNumber).toDartInt);
  }

  // The reference keeps its bridge, so it can still be released after Dart is closed.
  final WebBridge _bridge;

  /// The JavaScript PolyGlueData the generated bundle receives. Generated code passes it.
  final JSObject jsData;

  /// The number of bytes.
  int get size => (_bridge.property(jsData, 'size') as JSNumber).toDartInt;

  /// A reference to a range of the same storage, so the bytes are not copied.
  PolyGlueData slice(int offset, int length) => PolyGlueData._(_bridge, _bridge.call(jsData, 'slice', [offset.toJS, length.toJS]) as JSObject);

  /// An explicit copy of the bytes into an independent list.
  Uint8List toBytes() => (_bridge.call(jsData, 'toBytes', []) as JSUint8Array).toDart;

  /// Copies [bytes] into the shared bytes at [offset]. Bytes past the end throw [PolyGlueStatus.invalidArgument], and bytes another owner also holds are read-only and throw [PolyGlueStatus.invalidState].
  void write(Uint8List bytes, [int offset = 0]) {
    _bridge.call(jsData, 'write', [bytes.toJS, offset.toJS]);
  }

  /// Releases this reference at once. A second call does nothing, and a later use throws [PolyGlueStatus.staleHandle]. The storage lives on while a slice or native code still refers to it.
  void release() {
    _bridge.release(jsData);
  }

  static WebBridge get _support => PolyGlue.supportBridge('PolyGlueData');

  static JSObject get _class => _support.token('PolyGlueData');
}
