import 'polyglue_error_details.dart';
import 'polyglue_status.dart';

/// A call between languages that failed.
final class PolyGlueError implements Exception {
  const PolyGlueError(this.status, [this.details]);

  final PolyGlueStatus status;

  /// What the failing side reported, when it reported anything.
  final PolyGlueErrorDetails? details;

  /// Names the status and, when they are known, the operation, the phase and the message, so a log shows where the call failed.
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
