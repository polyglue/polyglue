import 'polyglue_error_details.dart';
import 'polyglue_status.dart';

export 'polyglue_error_details.dart';
export 'polyglue_status.dart';

final class PolyGlueError implements Exception {
  const PolyGlueError(this.status, [this.details]);

  final PolyGlueStatus status;

  /// The details the failing side published, when it published any.
  final PolyGlueErrorDetails? details;

  static void check(int code) {
    if (code != 0) {
      throw PolyGlueError(PolyGlueStatus.of(code));
    }
  }

  @override
  String toString() {
    final message = details?.message ?? '';
    return message.isNotEmpty ? message : 'PolyGlue status ${status.name} (${status.code})';
  }
}
