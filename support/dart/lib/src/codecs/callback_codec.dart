import '../bridge/bridge.dart';
import '../bridge/host_object.dart';
import '../bridge/method.dart';
import '../bridge/module.dart';
import '../bridge/reader.dart';
import '../bridge/ticket.dart';
import '../bridge/ticket_kind.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A callback, which is a Dart function on both ways.
abstract class CallbackCodec<T extends Function, R> extends Codec<T> {
  const CallbackCodec(this.module, this.name);

  final Module module;

  /// The start of the names of its functions.
  final String name;

  List<Codec<Object?>> get parameters;

  Codec<R> get result;

  /// A function that calls the callback of another language.
  T wrap(Ticket ticket);

  /// Calls the callback of another language.
  R call(Ticket ticket, List<Object?> arguments) => _signature.invoke('${name}_wire_call', ticket, arguments);

  Future<R> start(Ticket ticket, List<Object?> arguments) => _signature.launch('${name}_wire_call', ticket, arguments);

  /// Calls a Dart function.
  dynamic run(T function, List<dynamic> arguments);

  Method<R> get _signature => Method(module, name, parameters, result);

  @override
  T read(Reader reader) => wrap(reader.bridge.host.retain(TicketKind.provider, reader.take(32)));

  @override
  void write(Writer writer, T value) {
    final bridge = Bridge.of(module);
    writer.give(bridge.implement('${name}_wire_implement', HostObject<T>(bridge, () => value, [(_signature, run)])));
  }
}
