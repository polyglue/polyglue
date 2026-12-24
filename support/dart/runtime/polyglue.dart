import 'dart:ffi';
import 'dart:io';

import 'dart_attachment.dart';
import 'dart_bridge.dart';
import 'polyglue_binary.dart';
import 'polyglue_error.dart';

/// The app binary of this isolate. The support opens it on the first call that needs it, so the app never loads it by itself.
///
/// A missing binary fails that call and every later one with [PolyGlueStatus.missingBinary] and a message that names the file. The support never tries again, because a library that failed to load cannot load later in the same process.
abstract final class PolyGlue {
  static DartBridge? _bridge;
  static PolyGlueError? _failure;

  /// Opens the app binary now, so a missing binary fails here instead of at the first call. Only the web takes a [wasm] location, because a native binary is found by its name.
  static Future<void> load({Uri? wasm}) async {
    if (wasm != null) {
      throw ArgumentError.value(wasm, 'wasm', 'Only the web loads the app binary from a location');
    }

    _open();
  }

  /// The bridge a module calls through, after it checked the module's [contracts]. Generated code calls it once per module and isolate.
  static DartBridge require(Map<String, List<int>> contracts) {
    final bridge = _open();
    bridge.require(contracts);
    return bridge;
  }

  /// The app binary itself, for the app's own native exports that live in it, such as a test hook or a worker that native code starts.
  static DynamicLibrary get library => _open().library;

  /// The attachment of this isolate. Native code that calls a Dart service receives it and marks the call with `polyglue::dart::Entry`.
  static Pointer<DartAttachment> get attachment => _open().attachment;

  /// The attachment a release passes, or none once this isolate closed PolyGlue.
  static Pointer<DartAttachment> get releasing => _bridge?.releasing ?? nullptr;

  /// Clears the services this isolate set, closes its observations, releases the native references it still holds, waits until native code has released every Dart object it held and detaches the isolate. A later call fails with `closedContext`.
  static Future<void> close() async {
    final bridge = _bridge;

    if (bridge == null) {
      return;
    }

    await bridge.closeServices();
    bridge.close();
  }

  static DartBridge _open() {
    final failure = _failure;

    if (failure != null) {
      throw failure;
    }

    final opened = _bridge;

    if (opened != null) {
      return opened;
    }

    try {
      final bridge = DartBridge(_library());
      _bridge = bridge;
      return bridge;
    } on PolyGlueError catch (error) {
      _failure = error;
      rethrow;
    }
  }

  // Every platform opens the app binary by the name Flutter gives a plugin's native code: a framework on iOS and macOS, which dyld finds in the app's Frameworks folder, and a library from the search path elsewhere.
  static DynamicLibrary _library() {
    final file = Platform.isIOS || Platform.isMacOS ? '$polyglueBinary.framework/$polyglueBinary' : (Platform.isWindows ? '$polyglueBinary.dll' : 'lib$polyglueBinary.so');

    try {
      return DynamicLibrary.open(file);
    } on ArgumentError catch (error) {
      throw PolyGlueError(PolyGlueStatus.missingBinary, PolyGlueErrorDetails(polyglueBinary, 'load', 'PolyGlue could not open the app binary $file: ${error.message}'));
    }
  }
}
