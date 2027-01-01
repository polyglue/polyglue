import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

final class OptionalCodec<T extends Object> extends Codec<T?> {
  const OptionalCodec(this._value);

  final Codec<T> _value;

  @override
  T? read(Reader reader) => reader.flag() ? _value.read(reader) : null;

  @override
  void write(Writer writer, T? value) {
    writer.uint8(value == null ? 0 : 1);

    if (value != null) {
      _value.write(writer, value);
    }
  }
}
