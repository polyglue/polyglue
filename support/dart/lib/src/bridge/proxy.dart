import '../codecs/interface_codec.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import 'ticket.dart';

/// An object of another language that Dart holds. It has no member that a class sees, because the interface of the module names those.
abstract class Proxy {
  Proxy(Ticket ticket) : _ticket = ticket;

  final Ticket _ticket;
  late final InterfaceCodec<Object> _codec;

  /// Makes the proxy of an interface and remembers which interface it is.
  static T create<T extends Object>(InterfaceCodec<T> codec, Ticket ticket) {
    final value = codec.proxy(ticket);
    (value as Proxy)._codec = codec;
    return value;
  }

  static Ticket? find(Object? object) => object is Proxy ? object._ticket : null;

  static Ticket of(Object object) => find(object) ?? (throw _local);

  static InterfaceCodec<Object> codecOf(Object object) => object is Proxy ? object._codec : throw _local;

  static const _local = PolyGlueError(PolyGlueStatus.invalidArgument, PolyGlueErrorDetails('', 'call', 'The object lives in Dart, and only an object of another language has this operation'));
}
