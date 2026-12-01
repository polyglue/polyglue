import 'dart:typed_data';

import 'polyglue_bytes_view.dart';
import 'polyglue_error.dart';
import 'scalar_values.dart';

final class ScalarArray<T> {
  const ScalarArray(this.width, this._count, this._snapshot, this.read, this.write);

  final int width;
  final int Function(T) _count;
  final T Function(T) _snapshot;
  final T Function(Uint8List) read;
  final void Function(T, Uint8List, PolyGlueStatus) write;

  int byteLength(T value) {
    final count = _count(value);
    if (count > maxValueBytes ~/ width) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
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
// The native integer profile carries int64 as Dart int, which holds every int64 value on native platforms.
final int64NativeArray = _typed<Int64List>(8, Int64List.sublistView, (value) => Int64List.fromList(value).asUnmodifiableView());
final uint64Array = _bigIntArray(false);
final boolArray = ScalarArray<List<bool>>(1, (value) => value.length, List<bool>.unmodifiable, (bytes) => List<bool>.unmodifiable(bytes.map(decodeBool)), (value, bytes, _) {
  for (var i = 0; i < bytes.length; ++i) {
    bytes[i] = value[i] ? 1 : 0;
  }
});

final boolList = boolArray;
final int8List = _integerList(1, true, Int8List.sublistView);
final uint8List = _integerList(1, false, Uint8List.sublistView);
final int16List = _integerList(2, true, Int16List.sublistView);
final uint16List = _integerList(2, false, Uint16List.sublistView);
final int32List = _integerList(4, true, Int32List.sublistView);
final uint32List = _integerList(4, false, Uint32List.sublistView);
final int64List = int64Array;
final int64NativeList = _integerList(8, true, Int64List.sublistView);
final uint64List = uint64Array;
final float32List = _scalarList<double>(4, Float32List.sublistView, checkedFloat32);
final float64List = _scalarList<double>(8, Float64List.sublistView, (value) => value);

// An enum list crosses as signed 32-bit raw values and a flags list as unsigned 32-bit bits. Reading an unknown value fails with the element's own typed error.
ScalarArray<List<T>> nominalList<T>(bool signed, T Function(int) decode, int Function(T) encode) {
  List<int> view(TypedData bytes) => signed ? Int32List.sublistView(bytes) : Uint32List.sublistView(bytes);

  return ScalarArray<List<T>>(4, (value) => value.length, List<T>.unmodifiable, (bytes) => List<T>.unmodifiable(view(bytes).map(decode)), (value, bytes, _) {
    final output = view(bytes);
    for (var index = 0; index < output.length; ++index) {
      output[index] = encode(value[index]);
    }
  });
}

ScalarArray<List<int>> _integerList(int width, bool signed, List<int> Function(TypedData) view) {
  return _scalarList<int>(width, view, (value) => checkedInt(value, width * 8, signed));
}

ScalarArray<List<T>> _scalarList<T>(int width, List<T> Function(TypedData) view, T Function(T) check) {
  return ScalarArray<List<T>>(width, (value) => value.length, (value) => List<T>.unmodifiable(value.map(check)), (bytes) => List<T>.unmodifiable(view(bytes)), (value, bytes, invalid) {
    final output = view(bytes);
    try {
      for (var index = 0; index < output.length; ++index) {
        output[index] = check(value[index]);
      }
    } on RangeError {
      throw PolyGlueError(invalid);
    }
  });
}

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
