import 'polyglue_error_details.dart';
import 'polyglue_status.dart';

export 'polyglue_error_details.dart';
export 'polyglue_status.dart';

final class PolyGlueError implements Exception {
  const PolyGlueError(this.status, [this.details]);

  final PolyGlueStatus status;

  /// The details the failing side published, when it published any.
  final PolyGlueErrorDetails? details;

  /// The status a synchronous call of a Dart implementation reports for this failure: a status up to providerFailed, or conversionFailed when an adapter rejected a value. Any other status reports providerFailed.
  int get providerCode => (status.code > 0 && status.code <= PolyGlueStatus.providerFailed.code) || status == PolyGlueStatus.conversionFailed ? status.code : PolyGlueStatus.providerFailed.code;

  /// The status an async operation or a stream of a Dart implementation ends with after this failure: its own status when that is a terminal failure, such as cancelled, and providerFailed otherwise.
  int get completionCode => switch (status) {
    PolyGlueStatus.ok || PolyGlueStatus.drainPending || PolyGlueStatus.notReady => PolyGlueStatus.providerFailed.code,
    _ => status.code,
  };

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
