import 'dart:typed_data';

import '../polyglue_error.dart';

/// The right to end one async call of a Dart implementation.
abstract interface class Completion {
  /// The bytes are null for a method without a result.
  void complete(Uint8List? bytes);

  void fail(PolyGlueError failure);
}
