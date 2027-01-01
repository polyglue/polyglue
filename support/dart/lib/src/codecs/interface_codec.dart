import '../bridge/bridge.dart';
import '../bridge/host_object.dart';
import '../bridge/module.dart';
import '../bridge/proxy.dart';
import '../bridge/reader.dart';
import '../bridge/ticket.dart';
import '../bridge/ticket_kind.dart';
import '../bridge/writer.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import '../service.dart';
import 'codec.dart';
import 'foreign_interface.dart';

/// An interface. An object of another language becomes a proxy, a Dart object crosses as an owner, and it comes back as itself.
abstract class InterfaceCodec<T extends Object> extends Codec<T> implements Service<T> {
  const InterfaceCodec(this.module, this.name);

  final Module module;

  /// The start of the names of its functions.
  final String name;

  /// Its methods with the inherited ones first, or null when Dart only calls it.
  List<HostMethod<T>>? get methods => null;

  /// The interfaces of the module that extend it, the most derived ones first.
  List<InterfaceCodec<T>> get derived => const [];

  /// The class that calls an object of another language. Only [Proxy.create] calls it.
  T proxy(Ticket ticket);

  bool accepts(Object value) => value is T;

  /// The object of a ticket: the Dart object itself, or a proxy of the most derived interface it has.
  T open(Ticket ticket) {
    final bridge = Bridge.of(module);
    final host = bridge.host;
    final own = host.identify(ticket, name);

    if (own != 0) {
      ticket.release();
      return bridge.object(own).object as T;
    }

    return reference(ticket);
  }

  /// The proxy of the most derived interface that the object of a ticket has.
  T reference(Ticket ticket) {
    final host = Bridge.of(module).host;

    for (final codec in derived) {
      if (host.supports(ticket, codec.name)) {
        return Proxy.create(codec, ticket);
      }
    }

    return Proxy.create(this, ticket);
  }

  /// The same object as this interface when it has it, for an interface that extends one of another module.
  T? cast(Object value) {
    if (value is T) {
      return value;
    }

    final ticket = Proxy.find(value);
    final host = Bridge.of(module).host;
    return ticket != null && host.supports(ticket, name) ? Proxy.create(this, host.retain(TicketKind.provider, ticket.token)) : null;
  }

  /// Makes the owner of a Dart object as the most derived interface it implements.
  Ticket bind(T value) {
    if (value is ForeignInterface && !identical(value.interfaceCodec, this)) {
      return value.interfaceCodec.bind(value);
    }

    for (final codec in derived) {
      if (codec.implementable && codec.accepts(value)) {
        return codec.bind(value);
      }
    }

    return implementable ? host(() => value) : throw PolyGlueError(PolyGlueStatus.invalidArgument, PolyGlueErrorDetails('', 'call', 'Dart calls ${value.runtimeType} but the IDL does not let Dart implement it'));
  }

  bool get implementable => methods != null;

  /// Makes the owner of a Dart object, which its first call finds.
  Ticket host(T Function() find) {
    final bridge = Bridge.of(module);
    return bridge.implement('${name}_wire_implement', HostObject<T>(bridge, find, methods!));
  }

  @override
  T read(Reader reader) {
    final host = Bridge.of(module).host;
    final token = reader.take(32);
    final key = host.keyOf(reader.take(16));
    return key == 0 ? reference(host.retain(TicketKind.provider, token)) : reader.bridge.object(key).object as T;
  }

  @override
  void write(Writer writer, T value) {
    final ticket = Proxy.find(value);

    if (ticket != null) {
      writer.keep(ticket);
    } else {
      writer.give(bind(value));
    }
  }
}
