/// One owner a Dart implementation wrote into its result. Native code owns it once the whole result was written, and Dart still releases it when a later part of the result fails. Generated code creates it through the exchange.
final class PolyGlueTransfer {
  const PolyGlueTransfer(this.handOver, this.release);

  /// Gives up the owner without releasing it, because native code owns it now.
  final void Function() handOver;

  /// Releases the owner, because native code never received it.
  final void Function() release;
}
