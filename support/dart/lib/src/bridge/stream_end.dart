/// One end of a stream between Dart and native code, which closing PolyGlue ends.
abstract interface class StreamEnd {
  Future<void> close();
}
