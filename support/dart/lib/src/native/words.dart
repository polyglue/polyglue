import 'dart:typed_data';

/// 64-bit numbers on native platforms, where a Dart int holds all 64 bits.
abstract final class Words {
  static BigInt readSigned(ByteData data, int offset) => BigInt.from(data.getInt64(offset, Endian.host));

  static BigInt readUnsigned(ByteData data, int offset) => BigInt.from(data.getInt64(offset, Endian.host)).toUnsigned(64);

  static void write(ByteData data, int offset, BigInt value) => data.setInt64(offset, value.toSigned(64).toInt(), Endian.host);

  static (int, int) readDivided(ByteData data, int offset, int divisor) {
    final value = data.getInt64(offset, Endian.host);
    final rest = value % divisor;
    return ((value - rest) ~/ divisor, rest);
  }

  static void writeMultiplied(ByteData data, int offset, int value, int factor, int rest) => data.setInt64(offset, value * factor + rest, Endian.host);
}
