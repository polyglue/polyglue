import 'dart:typed_data';

import 'polyglue_error.dart';

final _floatBits = ByteData(8);

bool decodeBool(int word) => switch (word) {
  0 => false,
  1 => true,
  _ => throw const PolyGlueError(PolyGlueStatus.invalidDescriptor),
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

double checkedFloat32(double value) {
  _floatBits.setFloat32(0, value);
  final rounded = _floatBits.getFloat32(0);
  if (value.isFinite && rounded.isInfinite) {
    throw RangeError('Finite value is outside the float32 range');
  }
  return rounded;
}

int encodeFloat(double value, int width) {
  if (width == 32) {
    checkedFloat32(value);
    return _floatBits.getUint32(0);
  }
  _floatBits.setFloat64(0, value);
  return _floatBits.getInt64(0);
}

double decodeFloat(int word, int width) {
  if (width == 32) {
    if (word < 0 || word > 0xffffffff) {
      throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
    }
    _floatBits.setUint32(0, word);
    return _floatBits.getFloat32(0);
  }
  _floatBits.setInt64(0, word);
  return _floatBits.getFloat64(0);
}

bool sameFloat(double left, double right) {
  if (left.isNaN) {
    return right.isNaN;
  }
  return left == right && left.isNegative == right.isNegative;
}

int floatHash(double value) => value.isNaN ? double.nan.hashCode : value.hashCode;
