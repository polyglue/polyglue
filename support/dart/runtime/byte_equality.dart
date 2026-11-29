import 'dart:typed_data';

bool sameBytes(Uint8List left, Uint8List right) {
  if (left.length != right.length) {
    return false;
  }

  for (var i = 0; i < left.length; ++i) {
    if (left[i] != right[i]) {
      return false;
    }
  }

  return true;
}
