import 'dart:typed_data';

import 'scalar_arrays.dart';
import 'scalar_values.dart';

T snapshotResultValue<T>(T value) {
  final snapshot = switch (value) {
    Int8List items => int8Array.snapshot(items),
    Uint8List items => uint8Array.snapshot(items),
    Int16List items => int16Array.snapshot(items),
    Uint16List items => uint16Array.snapshot(items),
    Int32List items => int32Array.snapshot(items),
    Uint32List items => uint32Array.snapshot(items),
    Float32List items => float32Array.snapshot(items),
    Float64List items => float64Array.snapshot(items),
    List<bool> items => boolArray.snapshot(items),
    List<BigInt> items => List<BigInt>.unmodifiable(items),
    _ => value,
  };
  return snapshot as T;
}

bool sameResultValue(Object? left, Object? right) {
  if (left is List && right is List) {
    if (left.length != right.length) return false;
    for (var i = 0; i < left.length; ++i) {
      final first = left[i];
      final second = right[i];
      if (first is double && second is double ? !sameFloat(first, second) : first != second) return false;
    }
    return true;
  }

  if (left is double && right is double) {
    return sameFloat(left, right);
  }

  return left == right;
}

int resultValueHash(Object? value) {
  if (value is List) {
    return Object.hashAll(value.map((item) => item is double ? floatHash(item) : item.hashCode));
  }

  if (value is double) {
    return floatHash(value);
  }

  return value.hashCode;
}
