import 'polyglue_error.dart';

/// Runs an app adapter that converts an external type. A PolyGlueError passes through, and any other failure becomes a PolyGlueError with the conversionFailed status that names the failure in its message.
T convertExternal<T>(T Function() convert) {
  try {
    return convert();
  } on PolyGlueError {
    rethrow;
  } catch (failure) {
    throw PolyGlueError(PolyGlueStatus.conversionFailed, PolyGlueErrorDetails('', 'conversion', '$failure'));
  }
}
