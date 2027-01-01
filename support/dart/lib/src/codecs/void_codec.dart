import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// The result of a method that returns nothing.
final class VoidCodec extends Codec<void> {
  const VoidCodec();

  @override
  bool get empty => true;

  @override
  void read(Reader reader) {}

  @override
  void write(Writer writer, void value) {}
}
