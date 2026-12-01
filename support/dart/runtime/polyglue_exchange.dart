import 'dart_bridge.dart';

/// Says how interface references cross one call. A caller lends its arguments and adopts its results, and an implementation retains its arguments and transfers its result.
final class PolyGlueExchange {
  PolyGlueExchange.caller(this.bridge) : implementation = false;

  PolyGlueExchange.implementation(this.bridge) : implementation = true;

  final DartBridge bridge;
  final bool implementation;
  final List<ProviderOwner> lent = <ProviderOwner>[];

  /// Closes the Dart implementations lent for the call, once the call has returned.
  void close() {
    for (final owner in lent) {
      owner.close();
    }

    lent.clear();
  }
}
