/// A failure of the app whose own message fails as well.
final class UnprintableFailure implements Exception {
  @override
  String toString() => throw StateError('The failure cannot describe itself');
}
