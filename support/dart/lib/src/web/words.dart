import 'dart:typed_data';

/// 64-bit numbers on the web, where a Dart int is exact only up to 53 bits, so each half crosses alone.
abstract final class Words {
  static final _half = BigInt.from(0x100000000);

  static BigInt readSigned(ByteData data, int offset) => BigInt.from(data.getInt32(offset + 4, Endian.little)) * _half + _low(data, offset);

  static BigInt readUnsigned(ByteData data, int offset) => BigInt.from(data.getUint32(offset + 4, Endian.little)) * _half + _low(data, offset);

  static void write(ByteData data, int offset, BigInt value) {
    data.setUint32(offset, value.toUnsigned(32).toInt(), Endian.little);
    data.setUint32(offset + 4, (value >> 32).toUnsigned(32).toInt(), Endian.little);
  }

  static (int, int) readDivided(ByteData data, int offset, int divisor) {
    final value = readSigned(data, offset);
    final rest = value % BigInt.from(divisor);
    return (((value - rest) ~/ BigInt.from(divisor)).toInt(), rest.toInt());
  }

  static void writeMultiplied(ByteData data, int offset, int value, int factor, int rest) => write(data, offset, BigInt.from(value) * BigInt.from(factor) + BigInt.from(rest));

  static BigInt _low(ByteData data, int offset) => BigInt.from(data.getUint32(offset, Endian.little));
}
