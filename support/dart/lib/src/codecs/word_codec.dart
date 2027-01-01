import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// An int64 of the native integer profile, which a Dart int holds.
final class WordCodec extends Codec<int> {
  const WordCodec();

  @override
  int read(Reader reader) => reader.word();

  @override
  void write(Writer writer, int value) => writer.word(value);
}
