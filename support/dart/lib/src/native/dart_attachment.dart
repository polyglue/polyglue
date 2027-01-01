import 'dart:ffi';

/// The attachment of an isolate, which native code of the app names in a `polyglue::dart::Entry` before it calls a Dart implementation.
final class DartAttachment extends Opaque {}
