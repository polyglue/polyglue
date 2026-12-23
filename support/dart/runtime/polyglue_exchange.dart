import 'dart:ffi';

import 'dart_bridge.dart';
import 'polyglue_transfer.dart';

/// Says how interface references and shared buffers cross one call. A caller lends its arguments and adopts its results, and an implementation retains its arguments and transfers its result.
///
/// It is Finalizable, so the generated call keeps it, and the owners it holds, reachable until the end of the scope that makes the native call. Otherwise the collector could finalize a lent proxy, and release its token, while native code still uses the words copied from it.
final class PolyGlueExchange implements Finalizable {
  PolyGlueExchange.caller(this.bridge) : implementation = false;

  PolyGlueExchange.implementation(this.bridge) : implementation = true;

  final DartBridge bridge;
  final bool implementation;
  final List<ProviderOwner> lent = <ProviderOwner>[];

  /// The owners of the proxies a caller lends. The exchange only keeps them reachable during the call and never releases them.
  final List<ProviderOwner> held = <ProviderOwner>[];

  /// The shared buffers a caller lends inside other values. The exchange only keeps them reachable during the call, so the collector cannot release their tokens while native code reads the words copied from them.
  final List<Finalizable> kept = <Finalizable>[];

  /// The owners a Dart implementation wrote into its result, which native code receives only when the whole result was written.
  final List<PolyGlueTransfer> transfers = <PolyGlueTransfer>[];

  /// Writes the result of a Dart implementation and then hands its owners to native code. A part that cannot be written fails the call, and native code reads no word of it, so the owners written before it are released here.
  void deliver(void Function() write) {
    try {
      write();
    } catch (_) {
      for (final transfer in transfers) {
        transfer.release();
      }

      rethrow;
    }

    for (final transfer in transfers) {
      transfer.handOver();
    }
  }

  /// Runs a Dart implementation and then releases the callbacks it received, because a scoped callback is valid only during the call.
  R closeAfter<R>(R Function() call) {
    try {
      return call();
    } finally {
      close();
    }
  }

  /// Releases the Dart implementations lent for the call, or the callbacks a Dart implementation received, once the call has returned.
  void close() {
    for (final owner in lent) {
      owner.release();
    }

    lent.clear();
    held.clear();
    kept.clear();
  }
}
