import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';

/// Turns what the code of an app threw into the error that crosses to another language.
abstract final class Failure {
  /// The failure of a synchronous call of a Dart implementation. A PolyGlueError keeps its status and what it names.
  static PolyGlueError of(Object error) {
    final status = switch (error) {
      PolyGlueError(status: PolyGlueStatus.ok) => PolyGlueStatus.providerFailed,
      PolyGlueError(:final status) => status,
      OutOfMemoryError() => PolyGlueStatus.resourceExhausted,
      _ => PolyGlueStatus.providerFailed,
    };
    final known = error is PolyGlueError ? error.details : null;
    final phase = known == null || known.phase.isEmpty ? 'provider' : known.phase;
    return PolyGlueError(status, PolyGlueErrorDetails(known?.operation ?? '', phase, known?.message ?? message(error)));
  }

  /// The failure that ends an async call or a stream, which cannot end with a status that means to go on waiting.
  static PolyGlueError terminal(Object error) {
    final failure = of(error);
    final waits = failure.status == PolyGlueStatus.drainPending || failure.status == PolyGlueStatus.notReady;
    return waits ? PolyGlueError(PolyGlueStatus.providerFailed, failure.details) : failure;
  }

  /// Runs the adapter of an external type, whose failure is a conversion that failed.
  static T converting<T>(T Function() convert) {
    try {
      return convert();
    } on PolyGlueError {
      rethrow;
    } catch (error) {
      throw PolyGlueError(PolyGlueStatus.conversionFailed, PolyGlueErrorDetails('', 'conversion', message(error)));
    }
  }

  /// The app owns the class of its failure, so its toString can fail as well, and the failure itself must still reach its caller.
  static String message(Object error) {
    try {
      return error.toString();
    } catch (_) {
      return 'The failure has no message, because its toString failed';
    }
  }
}
