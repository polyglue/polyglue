import 'dart_bridge.dart';

/// Says how interface references cross one call. A caller lends its arguments and adopts its results, and an implementation retains its arguments and transfers its result.
final class PolyGlueExchange {
  PolyGlueExchange.caller(this.bridge) : implementation = false;

  PolyGlueExchange.implementation(this.bridge) : implementation = true;

  final DartBridge bridge;
  final bool implementation;
  final List<ProviderOwner> lent = <ProviderOwner>[];

  /// Runs a Dart implementation and then closes the callbacks it received, because a scoped callback is valid only during the call.
  R closeAfter<R>(R Function() call) {
    try {
      return call();
    } finally {
      close();
    }
  }

  /// Closes the Dart implementations lent for the call, or the callbacks a Dart implementation received, once the call has returned.
  void close() {
    for (final owner in lent) {
      owner.close();
    }

    lent.clear();
  }
}
