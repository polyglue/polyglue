import 'dart:ffi';

import 'dart_bridge.dart';
import 'polyglue_error.dart';

/// Encodes and decodes the elements of a list that crosses as one packed byte value. Each element has [width] words and the byte slots at [slots], and [owners] tells whether it holds references Dart takes over.
final class RecordListCodec<T> {
  const RecordListCodec(this.width, this.slots, this.write, this.read, {this.owners = false});

  final int width;
  final List<int> slots;
  final bool owners;
  final void Function(T value, Pointer<Uint64> words, DartByteValues values) write;
  final T Function(Pointer<Uint64> words, DartByteValues values) read;
}

/// Builds a read-only set from the keys native code sent, and rejects a repeated key.
Set<T> distinctSet<T>(List<T> items) {
  final keys = Set<T>.of(items);

  if (keys.length != items.length) {
    throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
  }

  return Set<T>.unmodifiable(keys);
}

/// Builds a read-only map from the entries native code sent, and rejects a repeated key.
Map<K, V> distinctMap<K, V>(List<MapEntry<K, V>> entries) {
  final byKey = Map<K, V>.fromEntries(entries);

  if (byKey.length != entries.length) {
    throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
  }

  return Map<K, V>.unmodifiable(byKey);
}
