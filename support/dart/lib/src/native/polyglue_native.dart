import 'dart:ffi';

import '../bridge/bridge.dart';
import '../polyglue_error.dart';
import '../polyglue_status.dart';
import 'dart_attachment.dart';
import 'native_host.dart';

export 'dart_attachment.dart';

/// What an app needs for native functions of its own in the app binary. The web has none.
abstract final class PolyGlueNative {
  /// The app binary, opened by the same rule as every call.
  static DynamicLibrary get library => (Bridge.current.host as NativeHost).library;

  /// The attachment of this isolate, for a `polyglue::dart::Entry` of native code that calls a Dart implementation.
  static Pointer<DartAttachment> get attachment => (Bridge.current.host as NativeHost).attachment;

  /// Throws the failure of a status that a native function returned.
  static void check(int status) {
    if (status != PolyGlueStatus.ok.code) {
      throw PolyGlueError(PolyGlueStatus.of(status));
    }
  }
}
