import 'dart:js_interop';

import 'web_bridge.dart';

/// Opens the JavaScript reference a weak reference locked to as the interface it names. Generated code passes it.
typedef PolyGlueWeakOpen<T> = T Function(WebBridge bridge, JSObject locked);

/// Names an implementation without keeping it alive.
///
/// On the Web it is the JavaScript PolyGlueWeakRef of the generated bundle. [lock] returns the implementation while some owner still holds it, or null after its last owner has gone. The JavaScript collector releases the weak ticket once nothing refers to it, and [release] releases it at once without affecting the implementation.
final class PolyGlueWeakRef<T> {
  PolyGlueWeakRef._(this._bridge, this.jsWeak, this._open);

  /// Wraps the JavaScript PolyGlueWeakRef a call returned or lent. Generated code calls it.
  factory PolyGlueWeakRef.wrap(WebBridge bridge, JSObject weak, PolyGlueWeakOpen<T> open) => PolyGlueWeakRef._(bridge, weak, open);

  final WebBridge _bridge;
  final PolyGlueWeakOpen<T> _open;

  /// The JavaScript PolyGlueWeakRef the generated bundle receives. Generated code passes it.
  final JSObject jsWeak;

  /// Whether this reference names no implementation at all.
  bool get isEmpty => (_bridge.property(jsWeak, 'isEmpty') as JSBoolean).toDart;

  /// The implementation while it lives, or null after its last owner has gone. The result is a strong reference, so the implementation stays alive until it is released.
  T? lock() {
    final locked = _bridge.call(jsWeak, 'lock', []);
    return locked == null ? null : _open(_bridge, locked as JSObject);
  }

  /// Releases the weak ticket at once. A second call does nothing, and the implementation is not affected.
  void release() {
    _bridge.call(jsWeak, 'release', []);
  }
}
