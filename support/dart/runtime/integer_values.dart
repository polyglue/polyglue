import 'polyglue_error.dart';

bool decodeBool(int word) => switch (word) {
  0 => false,
  1 => true,
  _ => throw const PolyGlueError(2),
};

int checkedInt(int value, int width, bool signed) {
  final exact = signed ? value.toSigned(width) : value.toUnsigned(width);
  if (exact != value) {
    throw RangeError('Value is outside the $width-bit integer range');
  }
  return value;
}

BigInt checkedBigInt(BigInt value, bool signed) {
  final exact = signed ? value.toSigned(64) : value.toUnsigned(64);
  if (exact != value) {
    throw RangeError('Value is outside the 64-bit integer range');
  }
  return value;
}

int decodeInt(int word, int width, bool signed) => signed ? word.toSigned(width) : word.toUnsigned(width);

BigInt decodeBigInt(int word, bool signed) {
  final value = BigInt.from(word);
  return signed ? value : value.toUnsigned(64);
}
