import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A 64-bit integer, which is a BigInt because a Dart int is exact only up to 53 bits on the web.
final class BigIntegerCodec extends Codec<BigInt> {
  const BigIntegerCodec({required this.signed});

  final bool signed;

  @override
  BigInt read(Reader reader) => signed ? reader.int64() : reader.uint64();

  @override
  void write(Writer writer, BigInt value) {
    final exact = signed ? value.toSigned(64) : value.toUnsigned(64);

    if (exact != value) {
      throw RangeError('$value is outside the 64-bit integer range');
    }

    writer.int64(value);
  }
}
