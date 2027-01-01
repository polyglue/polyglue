import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A set, which Dart receives read-only.
final class SetCodec<T> extends Codec<Set<T>> {
  const SetCodec(this._item);

  final Codec<T> _item;

  @override
  Set<T> read(Reader reader) => Set.unmodifiable([for (var left = reader.count(); left > 0; --left) _item.read(reader)]);

  @override
  void write(Writer writer, Set<T> value) {
    writer.uint32(value.length);

    for (final item in value) {
      _item.write(writer, item);
    }
  }
}
