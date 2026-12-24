import 'failure_message.dart';
import 'polyglue_error.dart';

/// Runs an app adapter that converts an external type. A PolyGlueError passes through, and any other failure becomes a PolyGlueError with the conversionFailed status that names the failure in its message.
T convertExternal<T>(T Function() convert) {
  try {
    return convert();
  } on PolyGlueError {
    rethrow;
  } catch (failure) {
    throw PolyGlueError(PolyGlueStatus.conversionFailed, PolyGlueErrorDetails('', 'conversion', failureMessage(failure)));
  }
}

/// Passes a representation of an app adapter, or an object of a class the IDL names, to the Dart Web files. The app names the class the package exports, which the analyzer reads as the native class and a web build compiles as the web class, so the cast always succeeds on the web.
T representationValue<T>(Object? value) => value as T;
