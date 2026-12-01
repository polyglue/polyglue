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

  /// Names the status and, when the failing side published them, the operation, phase and message, so a log shows where the call failed.
  @override
  String toString() {
    final summary = 'PolyGlue status ${status.name} (${status.code})';
    final known = details;

    if (known == null) {
      return summary;
    }

    final place = known.operation.isEmpty ? '' : ' in ${known.operation} (${known.phase})';
    final message = known.message.isEmpty || known.message == summary ? '' : ': ${known.message}';
    return '$summary$place$message';
  }
}
