import 'bridge/bridge.dart';
import 'bridge/proxy.dart';
import 'codecs/interface_codec.dart';
import 'service.dart';

/// Sets and gets the implementation of an interface that every language of the app reaches.
abstract final class ServiceRegistry {
  /// Replaces the implementation of a service. Other languages call a Dart implementation from any thread: a synchronous call from another thread waits while this isolate runs it, and the isolate runs async methods on its event loop.
  static void set<T extends Object>(Service<T> service, T implementation) {
    final codec = service as InterfaceCodec<T>;
    final host = Bridge.of(codec.module).host;
    final reference = Proxy.find(implementation);

    if (reference != null) {
      host.setService(codec.name, reference);
      return;
    }

    final owner = codec.bind(implementation);

    try {
      host.setService(codec.name, owner);
    } finally {
      owner.release();
    }
  }

  /// A reference that finds the current implementation at every call, so it can be obtained before any language sets one.
  static T get<T extends Object>(Service<T> service) {
    final codec = service as InterfaceCodec<T>;
    return Proxy.create(codec, Bridge.of(codec.module).host.getService(codec.name));
  }

  /// Empties the slot, whatever language filled it.
  static void clear<T extends Object>(Service<T> service) {
    final codec = service as InterfaceCodec<T>;
    Bridge.of(codec.module).host.clearService(codec.name);
  }

  static bool contains<T extends Object>(Service<T> service) {
    final codec = service as InterfaceCodec<T>;
    return Bridge.of(codec.module).host.containsService(codec.name);
  }
}
