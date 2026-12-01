import 'polyglue_status.dart';

export 'polyglue_status.dart';

final class PolyGlueError implements Exception {
  const PolyGlueError(this.status);

  final PolyGlueStatus status;

  static void check(int code) {
    if (code != 0) {
      throw PolyGlueError(PolyGlueStatus.of(code));
    }
  }

  @override
  String toString() => 'PolyGlue status ${status.name} (${status.code})';
}
