import 'bridge/bridge.dart';
import 'bridge/proxy.dart';
import 'bridge/ticket.dart';
import 'codecs/interface_codec.dart';

/// Names an object of another language without keeping it alive.
///
/// The collector releases the reference when nothing refers to it, and [release] releases it at once, without any effect on the object.
final class PolyGlueWeakRef<T extends Object> {
  /// A weak reference to [value], which another language implements.
  factory PolyGlueWeakRef(T value) => PolyGlueWeakRef.own(Bridge.current.host.weaken(Proxy.of(value)), Proxy.codecOf(value));

  /// Wraps a ticket of the runtime. Generated code calls it.
  PolyGlueWeakRef.own(this.ticket, this._codec);

  /// The ticket of the runtime. Generated code reads it.
  final Ticket ticket;

  final InterfaceCodec<Object> _codec;

  /// The object while it lives, or null after its last owner is gone. The result keeps the object alive.
  T? lock() {
    final owner = Bridge.current.host.upgrade(ticket);
    return owner == null ? null : _codec.open(owner) as T;
  }

  void release() => ticket.release();
}
