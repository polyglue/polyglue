import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

final class BooleanCodec extends Codec<bool> {
  const BooleanCodec();

  @override
  bool read(Reader reader) => reader.flag();

  @override
  void write(Writer writer, bool value) => writer.uint8(value ? 1 : 0);
}
