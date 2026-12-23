import 'dart:typed_data';

import 'byte_equality.dart';
import 'scalar_arrays.dart';
import 'scalar_values.dart';
import 'value_lists.dart';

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
    List<Never> items => List<Never>.unmodifiable(items),
    List<bool> items => boolArray.snapshot(items),
    List<BigInt> items => List<BigInt>.unmodifiable(items),
    List<int> items => List<int>.unmodifiable(items),
    List<double> items => List<double>.unmodifiable(items),
    List<String> items => textList.snapshot(items),
    List<Uint8List> items => byteList.snapshot(items),
    List items => _snapshotItems(items),
    Set items => items.toSet(),
    _ => value,
  };
  return snapshot as T;
}

// Copies a list of any other element type. The copy keeps the element type of the list, which the static type here no longer names.
List<Object?> _snapshotItems(List<Object?> items) {
  final copy = items.toList(growable: false);

  for (var index = 0; index < copy.length; ++index) {
    copy[index] = snapshotResultValue(copy[index]);
  }

  return copy;
}

bool sameResultValue(Object? left, Object? right) {
  if (left is Set && right is Set) {
    return left.length == right.length && left.containsAll(right);
  }

  if (left is Map && right is Map) {
    if (left.length != right.length) return false;
    for (final entry in left.entries) {
      if (!right.containsKey(entry.key) || !sameResultValue(entry.value, right[entry.key])) return false;
    }
    return true;
  }

  if (left is List && right is List) {
    if (left.length != right.length) return false;
    for (var i = 0; i < left.length; ++i) {
      final first = left[i];
      final second = right[i];
      if (first is Uint8List && second is Uint8List) {
        if (!sameBytes(first, second)) return false;
      } else if ((first is List && second is List) || (first is Set && second is Set) || (first is Map && second is Map)) {
        if (!sameResultValue(first, second)) return false;
      } else if (first is double && second is double ? !sameFloat(first, second) : first != second) {
        return false;
      }
    }
    return true;
  }

  if (left is double && right is double) {
    return sameFloat(left, right);
  }

  return left == right;
}

int resultValueHash(Object? value) {
  if (value is Set) {
    return Object.hashAllUnordered(value);
  }

  if (value is Map) {
    return Object.hashAllUnordered(value.entries.map((entry) => Object.hash(entry.key, resultValueHash(entry.value))));
  }

  if (value is List) {
    return Object.hashAll(
      value.map(
        (item) => switch (item) {
          Uint8List bytes => Object.hashAll(bytes),
          List nested => resultValueHash(nested),
          Set nested => resultValueHash(nested),
          Map nested => resultValueHash(nested),
          double scalar => floatHash(scalar),
          _ => item.hashCode,
        },
      ),
    );
  }

  if (value is double) {
    return floatHash(value);
  }

  return value.hashCode;
}
