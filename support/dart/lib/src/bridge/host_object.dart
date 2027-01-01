import 'dart:async';
import 'dart:typed_data';

import 'bridge.dart';
import 'completion.dart';
import 'failure.dart';
import 'method.dart';
import 'reader.dart';
import 'writer.dart';

/// One method of a Dart implementation: its description and the call on the object.
typedef HostMethod<T> = (Method<Object?>, dynamic Function(T object, List<dynamic> arguments));

/// A Dart object or function that native code holds.
final class HostObject<T extends Object> {
  HostObject(this._bridge, this._find, this._methods);

  final Bridge _bridge;
  final T Function() _find;
  final List<HostMethod<T>> _methods;

  /// Completes when the last native owner is gone.
  final released = Completer<void>();

  T get object => _find();

  /// Runs a synchronous method and gives its result to [answer], unless it has none.
  void call(int method, Uint8List arguments, void Function(Uint8List bytes) answer) {
    final reader = Reader(_bridge, arguments);

    try {
      final (description, invoke) = _methods[method];
      final result = invoke(_find(), description.read(reader));

      if (!description.result.empty) {
        Writer.encodeResult(_bridge, description.result, result, answer);
      }
    } finally {
      reader.close();
    }
  }

  /// Runs an async method on the event loop and ends its completion.
  Future<void> start(int method, Uint8List arguments, Completion completion) async {
    try {
      final (description, invoke) = _methods[method];
      final result = await (invoke(_find(), description.read(Reader(_bridge, arguments))) as Future<Object?>);

      if (description.result.empty) {
        completion.complete(null);
      } else {
        Writer.encodeResult(_bridge, description.result, result, completion.complete);
      }
    } catch (error) {
      completion.fail(Failure.terminal(error));
    }
  }
}
