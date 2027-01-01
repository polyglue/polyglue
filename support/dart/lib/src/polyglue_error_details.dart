/// The operation, phase and safe message that explain a failed call across languages.
final class PolyGlueErrorDetails {
  const PolyGlueErrorDetails(this.operation, this.phase, this.message);

  final String operation;
  final String phase;
  final String message;
}
