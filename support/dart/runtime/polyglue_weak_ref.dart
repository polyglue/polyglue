import 'dart:ffi';

import 'dart_bridge.dart';
import 'polyglue.dart';
import 'polyglue_error.dart';
import 'polyglue_exchange.dart';
import 'polyglue_token.dart';
import 'polyglue_transfer.dart';

part 'weak_natives.dart';

/// Opens the owner token a weak reference upgraded to as the interface it names. Generated code passes it.
typedef PolyGlueWeakOpen<T> = T Function(DartBridge bridge, Pointer<Uint64> owner);

/// Names an implementation without keeping it alive.
///
/// [lock] returns the implementation while some owner still holds it, or null after its last owner has gone. The collector releases the weak ticket once nothing refers to it, and [release] releases it at once without affecting the implementation.
final class PolyGlueWeakRef<T> implements Finalizable {
  PolyGlueWeakRef._(this._natives, this._bridge, this._handle, this._open) : isEmpty = _handle == nullptr {
    if (_handle != nullptr) {
      _natives.finalizer.attach(this, _handle.cast(), detach: this);
    }
  }

  // The isolate holds every weak ticket it keeps, so locking one fails once the isolate closes. A ticket it cannot hold is released here.
  factory PolyGlueWeakRef._keep(_WeakNatives natives, DartBridge bridge, Pointer<PolyGlueToken> weak, PolyGlueWeakOpen<T> open) {
    final kept = PolyGlueWeakRef._(natives, bridge, weak, open);

    try {
      PolyGlueError.check(bridge.hold(weak));
    } catch (_) {
      kept.release();
      rethrow;
    }

    return kept;
  }

  /// A weak reference to the implementation a native owner holds. Generated code calls it from the weaken function of an interface.
  factory PolyGlueWeakRef.weaken(DartBridge bridge, ProviderOwner owner, PolyGlueWeakOpen<T> open) {
    final natives = _WeakNatives.instance;
    return PolyGlueWeakRef._keep(natives, bridge, natives.take((weak) => bridge.weaken(owner, weak)), open);
  }

  /// Takes over the weak ticket that native code wrote into the words of a call, and clears those words, so native code releases only the tickets Dart never took over. An empty ticket names no implementation. Generated code calls it.
  factory PolyGlueWeakRef.adopt(DartBridge bridge, Pointer<Uint64> words, int offset, PolyGlueWeakOpen<T> open) {
    final natives = _WeakNatives.instance;

    if (_empty(words, offset)) {
      return PolyGlueWeakRef._(natives, bridge, nullptr, open);
    }

    final weak = natives.token().cast<Uint64>();

    for (var index = 0; index < 4; ++index) {
      weak[index] = words[offset + index];
      words[offset + index] = 0;
    }

    return PolyGlueWeakRef._keep(natives, bridge, weak.cast(), open);
  }

  /// Retains a weak ticket native code lent a Dart implementation, so the implementation may keep it after its call. Generated code calls it.
  factory PolyGlueWeakRef.retain(DartBridge bridge, Pointer<Uint64> words, int offset, PolyGlueWeakOpen<T> open) {
    final natives = _WeakNatives.instance;

    if (_empty(words, offset)) {
      return PolyGlueWeakRef._(natives, bridge, nullptr, open);
    }

    return PolyGlueWeakRef._keep(natives, bridge, natives.take((weak) => natives.retain((words + offset).cast(), weak)), open);
  }

  /// Takes the weak ticket native code transferred to a caller, or retains the one it lent a Dart implementation, as the exchange of the call decides. Generated code calls it.
  factory PolyGlueWeakRef.receive(PolyGlueExchange exchange, Pointer<Uint64> words, int offset, PolyGlueWeakOpen<T> open) {
    return exchange.implementation ? PolyGlueWeakRef.retain(exchange.bridge, words, offset, open) : PolyGlueWeakRef.adopt(exchange.bridge, words, offset, open);
  }

  final _WeakNatives _natives;
  final DartBridge _bridge;
  final PolyGlueWeakOpen<T> _open;
  Pointer<PolyGlueToken> _handle;

  /// Whether this reference names no implementation at all.
  final bool isEmpty;

  /// The implementation while it lives, or null after its last owner has gone. The result is a strong reference, so the implementation stays alive until it is released.
  T? lock() {
    if (isEmpty) {
      return null;
    }

    final weak = _borrow();
    final owner = _natives.token();
    final present = _natives.allocateBytes(4).cast<Uint32>();

    try {
      if (present == nullptr) {
        throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
      }

      PolyGlueError.check(_bridge.upgrade(weak, owner, present));
      return present.value == 0 ? null : _open(_bridge, owner.cast());
    } finally {
      _natives.free(present.cast());
      _natives.free(owner.cast());
    }
  }

  /// Releases the weak ticket at once. A second call does nothing, and the implementation is not affected.
  void release() {
    final handle = _handle;

    if (handle == nullptr) {
      return;
    }

    PolyGlueError.check(_natives.release(handle));
    _natives.finalizer.detach(this);
    _natives.free(handle.cast());
    _handle = nullptr;
  }

  /// Lends the weak ticket to native code for a call, which the exchange keeps it reachable for, or hands native code a new ticket from a Dart implementation. Generated code calls it.
  void send(PolyGlueExchange exchange, Pointer<Uint64> words, int offset) {
    if (isEmpty || !exchange.implementation) {
      encode(words, offset);
      exchange.kept.add(this);
      return;
    }

    final copy = PolyGlueWeakRef._(_natives, _bridge, _natives.take((weak) => _natives.retain(_borrow(), weak)), _open)..encode(words, offset);
    exchange.transfers.add(PolyGlueTransfer(copy._handOver, copy.release));
  }

  /// Copies the weak ticket into the words of a call while the call holds this reference. An empty reference crosses as an empty ticket. Generated code calls it.
  void encode(Pointer<Uint64> words, int offset) {
    if (isEmpty) {
      _clear(words, offset);
      return;
    }

    final handle = _borrow().cast<Uint64>();

    for (var index = 0; index < 4; ++index) {
      words[offset + index] = handle[index];
    }
  }

  // Gives up the ticket without releasing it, because native code owns it now.
  void _handOver() {
    _natives.finalizer.detach(this);
    _natives.free(_handle.cast());
    _handle = nullptr;
  }

  Pointer<PolyGlueToken> _borrow() {
    final handle = _handle;

    if (handle == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.staleHandle);
    }

    return handle;
  }

  static bool _empty(Pointer<Uint64> words, int offset) => words[offset] == 0 && words[offset + 1] == 0 && words[offset + 2] == 0 && words[offset + 3] == 0;

  static void _clear(Pointer<Uint64> words, int offset) {
    for (var index = 0; index < 4; ++index) {
      words[offset + index] = 0;
    }
  }
}
