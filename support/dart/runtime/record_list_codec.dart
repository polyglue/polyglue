import 'dart:ffi';

import 'dart_bridge.dart';

/// Encodes and decodes the elements of a list that crosses as one packed byte value. Each element has [width] words and the byte slots at [slots].
final class RecordListCodec<T> {
  const RecordListCodec(this.width, this.slots, this.write, this.read);

  final int width;
  final List<int> slots;
  final void Function(T value, Pointer<Uint64> words, DartByteValues values) write;
  final T Function(Pointer<Uint64> words, DartByteValues values) read;
}
