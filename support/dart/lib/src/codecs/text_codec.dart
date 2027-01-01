import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

final class TextCodec extends Codec<String> {
  const TextCodec();

  @override
  String read(Reader reader) => reader.text();

  @override
  void write(Writer writer, String value) => writer.text(value);
}
