import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A list, which Dart receives read-only.
final class ListCodec<T> extends Codec<List<T>> {
  const ListCodec(this._item);

  final Codec<T> _item;

  @override
  List<T> read(Reader reader) => List.unmodifiable([for (var left = reader.count(); left > 0; --left) _item.read(reader)]);

  @override
  void write(Writer writer, List<T> value) {
    writer.uint32(value.length);

    for (final item in value) {
      _item.write(writer, item);
    }
  }
}
