import 'dart:ffi';

import '../bridge/bridge.dart';
import '../bridge/host.dart';
import '../polyglue_binary.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import 'native_host.dart';

/// Opens the app binary on native platforms.
abstract final class Platform {
  static PolyGlueError? _failure;

  static Future<void> load(Uri? wasm) async {
    if (wasm != null) {
      throw ArgumentError.value(wasm, 'wasm', 'Only the web loads the app binary from a location');
    }

    Bridge.current;
  }

  /// A failure is final, because a library that failed to load cannot load later in the same process.
  static Host open(Bridge bridge) {
    if (_failure case final failure?) {
      throw failure;
    }

    try {
      return NativeHost(_library(), bridge);
    } on PolyGlueError catch (error) {
      _failure = error;
      rethrow;
    }
  }

  // Every platform opens the app binary by the usual name of a Dart plugin: a framework on iOS and macOS, which dyld finds in the Frameworks folder of the app, and a library of the search path elsewhere.
  static DynamicLibrary _library() {
    final file = switch (Abi.current()) {
      Abi.iosArm64 || Abi.iosX64 || Abi.iosArm || Abi.macosArm64 || Abi.macosX64 => '$polyglueBinary.framework/$polyglueBinary',
      Abi.windowsArm64 || Abi.windowsX64 || Abi.windowsIA32 => '$polyglueBinary.dll',
      _ => 'lib$polyglueBinary.so',
    };

    try {
      return DynamicLibrary.open(file);
    } on ArgumentError catch (error) {
      throw PolyGlueError(PolyGlueStatus.missingBinary, PolyGlueErrorDetails(polyglueBinary, 'load', 'PolyGlue could not open the app binary $file: ${error.message}'));
    }
  }
}
