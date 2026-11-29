import 'dart:typed_data';

import 'byte_equality.dart';
import 'scalar_values.dart';

T snapshotResultValue<T>(T value) {
  return value is Uint8List ? Uint8List.fromList(value).asUnmodifiableView() as T : value;
}

bool sameResultValue(Object? left, Object? right) {
  if (left is Uint8List && right is Uint8List) {
    return sameBytes(left, right);
  }

  if (left is double && right is double) {
    return sameFloat(left, right);
  }

  return left == right;
}

int resultValueHash(Object? value) {
  if (value is Uint8List) {
    return Object.hashAll(value);
  }

  if (value is double) {
    return floatHash(value);
  }

  return value.hashCode;
}
