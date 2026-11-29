final class PolyGlueError implements Exception {
  const PolyGlueError(this.status);

  final int status;

  static void check(int status) {
    if (status != 0) {
      throw PolyGlueError(status);
    }
  }

  @override
  String toString() => 'PolyGlue status $status';
}
