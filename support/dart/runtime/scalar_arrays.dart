import 'dart:typed_data';

import 'polyglue_error.dart';
import 'scalar_values.dart';

final class ScalarArray<T> {
  const ScalarArray(this.width, this._count, this._snapshot, this.read, this.write);

  final int width;
  final int Function(T) _count;
  final T Function(T) _snapshot;
  final T Function(Uint8List) read;
  final void Function(T, Uint8List, int) write;

  int byteLength(T value) {
    final count = _count(value);
    if (count > (64 * 1024 * 1024) ~/ width) {
      throw const PolyGlueError(10);
    }
    return count * width;
  }

  T snapshot(T value) {
    byteLength(value);
    return _snapshot(value);
  }
}

final int8Array = _typed<Int8List>(1, Int8List.sublistView, (value) => Int8List.fromList(value).asUnmodifiableView());
final uint8Array = _typed<Uint8List>(1, Uint8List.sublistView, (value) => Uint8List.fromList(value).asUnmodifiableView());
final int16Array = _typed<Int16List>(2, Int16List.sublistView, (value) => Int16List.fromList(value).asUnmodifiableView());
final uint16Array = _typed<Uint16List>(2, Uint16List.sublistView, (value) => Uint16List.fromList(value).asUnmodifiableView());
final int32Array = _typed<Int32List>(4, Int32List.sublistView, (value) => Int32List.fromList(value).asUnmodifiableView());
final uint32Array = _typed<Uint32List>(4, Uint32List.sublistView, (value) => Uint32List.fromList(value).asUnmodifiableView());
final float32Array = _typed<Float32List>(4, Float32List.sublistView, (value) => Float32List.fromList(value).asUnmodifiableView());
final float64Array = _typed<Float64List>(8, Float64List.sublistView, (value) => Float64List.fromList(value).asUnmodifiableView());
final int64Array = _bigIntArray(true);
final uint64Array = _bigIntArray(false);
final boolArray = ScalarArray<List<bool>>(1, (value) => value.length, List<bool>.unmodifiable, (bytes) => List<bool>.unmodifiable(bytes.map(decodeBool)), (value, bytes, _) {
  for (var i = 0; i < bytes.length; ++i) {
    bytes[i] = value[i] ? 1 : 0;
  }
});

ScalarArray<T> _typed<T extends TypedData>(int width, T Function(TypedData) view, T Function(T) copy) {
  return ScalarArray<T>(width, (value) => value.lengthInBytes ~/ width, copy, (bytes) => copy(view(bytes)), (value, bytes, _) => bytes.setAll(0, Uint8List.sublistView(value)));
}

ScalarArray<List<BigInt>> _bigIntArray(bool signed) {
  return ScalarArray<List<BigInt>>(
    8,
    (value) => value.length,
    (value) => List<BigInt>.unmodifiable(value.map((item) => checkedBigInt(item, signed))),
    (bytes) {
      final words = ByteData.sublistView(bytes);
      return List<BigInt>.unmodifiable(List<BigInt>.generate(bytes.length ~/ 8, (i) => decodeBigInt(words.getInt64(i * 8, Endian.host), signed)));
    },
    (value, bytes, invalid) {
      final words = ByteData.sublistView(bytes);
      for (var i = 0; i < bytes.length ~/ 8; ++i) {
        final item = value[i];
        if ((signed ? item.toSigned(64) : item.toUnsigned(64)) != item) {
          throw PolyGlueError(invalid);
        }
        words.setInt64(i * 8, item.toSigned(64).toInt(), Endian.host);
      }
    },
  );
}
