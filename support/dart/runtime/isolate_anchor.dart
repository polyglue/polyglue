part of 'dart_bridge.dart';

// The isolate keeps one anchor per open bridge until it ends, so the native finalizer attached to it runs only when the isolate group shuts down.
final class _IsolateAnchor implements Finalizable {}
