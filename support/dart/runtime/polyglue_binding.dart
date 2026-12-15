import 'polyglue_error.dart';
import 'polyglue_status.dart';

/// Carries the provider an implementation of a derived interface binds to when it crosses as a base interface. Only generated code creates and reads it, on Dart Native and on Dart Web.
final class PolyGlueBinding {
  PolyGlueBinding(this.bridge);

  /// The bridge of the call, which the generated code of the derived interface binds through.
  final Object bridge;

  Object? _provided;

  void provide(Object provided) {
    _provided = provided;
  }

  /// An override of polyglueProvide that binds nothing breaks the crossing, so it fails instead of binding a narrower interface.
  Object take() => _provided ?? (throw const PolyGlueError(PolyGlueStatus.invalidState));
}
