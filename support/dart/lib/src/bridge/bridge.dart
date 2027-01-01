import 'dart:async';
import 'dart:math';

import '../native/platform.dart' if (dart.library.js_interop) '../web/platform.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import 'host.dart';
import 'host_object.dart';
import 'module.dart';
import 'stream_end.dart';
import 'ticket.dart';
import 'watched.dart';

/// The connection of this isolate to the app binary: the objects native code holds of it and what it holds of native code.
final class Bridge {
  Bridge._() {
    host = Platform.open(this);
  }

  static Bridge? _current;

  /// The connection, which the first use opens.
  static Bridge get current {
    final bridge = _current ??= Bridge._();

    if (bridge._closed) {
      throw closed;
    }

    return bridge;
  }

  /// The connection for a call into a module, whose first use checks its contract and offers its named classes.
  static Bridge of(Module module) {
    final bridge = current;

    if (!bridge._modules.contains(module)) {
      bridge.host.verify(module);
      bridge._modules.add(module);

      for (final implementation in module.implementations?.call() ?? const []) {
        implementation.offer(bridge);
      }
    }

    return bridge;
  }

  static const closed = PolyGlueError(PolyGlueStatus.closedContext, PolyGlueErrorDetails('', 'call', 'PolyGlue is closed in Dart'));
  static const _firstLimit = 64;

  late final Host host;
  final _modules = <Module>{};
  final _objects = <int, HostObject<Object>>{};
  final _streams = <StreamEnd>{};
  var _tickets = <WeakReference<Ticket>>[];
  int _limit = _firstLimit;
  int _nextKey = 1;
  int _pending = 0;
  bool _closed = false;

  bool get isClosed => _closed;

  /// A key that no object or watch of this isolate has. Key 0 names none.
  int nextKey() {
    if (_nextKey > 0xffffffff) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    return _nextKey++;
  }

  /// Makes the owner of a Dart object through a function of its module.
  Ticket implement(String function, HostObject<Object> object) {
    final key = nextKey();
    _objects[key] = object;

    try {
      return host.implement(function, key);
    } catch (_) {
      _objects.remove(key);
      rethrow;
    }
  }

  /// The Dart object that native code reaches by a key.
  HostObject<Object> object(int key) => _objects[key] ?? (throw const PolyGlueError(PolyGlueStatus.staleHandle));

  /// Forgets an object whose last native owner is gone.
  void drop(int key) => _objects.remove(key)?.released.complete();

  /// Keeps a stream until it ends, so closing ends it.
  void track(StreamEnd stream) => _streams.add(stream);

  void forget(StreamEnd stream) => _streams.remove(stream);

  /// Remembers a ticket without keeping it alive, so closing releases it. An isolate that only waits may never collect it.
  void own(Ticket ticket) {
    if (_tickets.length >= _limit) {
      _tickets.removeWhere((entry) => !(entry.target?.isOpen ?? false));
      _limit = max(_firstLimit, _tickets.length * 2);
    }

    _tickets.add(WeakReference(ticket));
  }

  /// Completes when an operation has ended.
  Future<void> ended(Ticket operation) {
    final outcome = Completer<void>();
    enter();

    void finish() {
      leave();
      outcome.complete();
    }

    try {
      host.watch(Watched.operation, operation, finish);
    } catch (_) {
      leave();
      rethrow;
    }

    return outcome.future;
  }

  /// Counts work that must end before this isolate can leave.
  void enter() => ++_pending;

  void leave() => --_pending;

  /// Clears the services of this isolate, ends its streams, releases what it holds and waits until native code released its objects.
  static Future<void> close() async {
    final bridge = _current;

    if (bridge == null || bridge._closed) {
      return;
    }

    bridge.host.closeServices();
    await Future.wait([for (final stream in bridge._streams.toList()) stream.close()]);

    // An implementation may close while native code calls it, so the tickets go after that call returned.
    await Future<void>.value();
    bridge._release();
    await Future.wait([for (final object in bridge._objects.values) object.released.future]);

    if (bridge._closed) {
      return;
    }

    if (bridge._pending != 0 || bridge._objects.isNotEmpty || bridge._streams.isNotEmpty) {
      throw const PolyGlueError(PolyGlueStatus.drainPending);
    }

    bridge.host.detach();
    bridge._closed = true;
  }

  // A native destructor can call a Dart implementation, which can receive new tickets, so the list is taken first.
  void _release() {
    final tickets = _tickets;
    _tickets = [];
    _limit = _firstLimit;

    for (final entry in tickets) {
      entry.target?.release();
    }
  }
}
