import 'dart:typed_data';

import '../codecs/codec.dart';
import 'bridge.dart';
import 'module.dart';
import 'proxy.dart';
import 'reader.dart';
import 'ticket.dart';
import 'writer.dart';

/// Describes one function of a module: its name, the types of its parameters and the type of its result.
final class Method<R> {
  const Method(this.module, this.name, this.parameters, this.result);

  final Module module;
  final String name;
  final List<Codec<Object?>> parameters;
  final Codec<R> result;

  /// Calls the method on a proxy, or a static one without an object.
  R call(Proxy? self, List<Object?> arguments) => invoke('${name}_wire', self == null ? null : Proxy.of(self), arguments);

  /// Starts an async method, whose future also carries a failure of the start.
  Future<R> start(Proxy? self, List<Object?> arguments) => launch('${name}_wire', self == null ? null : Proxy.of(self), arguments);

  R invoke(String function, Ticket? self, List<Object?> arguments) {
    final bridge = Bridge.of(module);
    return _pass(bridge, arguments, (block) => bridge.host.call(function, self, block, (bytes) => Reader.decode(bridge, bytes, result)));
  }

  Future<R> launch(String function, Ticket? self, List<Object?> arguments) async {
    final bridge = Bridge.of(module);
    final operation = _pass(bridge, arguments, (block) => bridge.host.start(function, self, block));

    try {
      await bridge.ended(operation);
      final R value = bridge.host.take(operation, (bytes) => Reader.decode(bridge, bytes, result), empty: result.empty);
      return value;
    } finally {
      operation.release();
    }
  }

  /// Reads the arguments of a call to a Dart implementation.
  List<Object?> read(Reader reader) {
    final arguments = [for (final parameter in parameters) parameter.read(reader)];
    reader.finish();
    return arguments;
  }

  T _pass<T>(Bridge bridge, List<Object?> arguments, T Function(Uint8List block) call) {
    final writer = Writer(bridge);

    try {
      for (var index = 0; index < parameters.length; ++index) {
        parameters[index].write(writer, arguments[index]);
      }

      return writer.lend(call);
    } finally {
      writer.close();
    }
  }
}
