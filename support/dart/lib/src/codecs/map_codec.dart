import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A map, which Dart receives read-only.
final class MapCodec<K, V> extends Codec<Map<K, V>> {
  const MapCodec(this._key, this._value);

  final Codec<K> _key;
  final Codec<V> _value;

  @override
  Map<K, V> read(Reader reader) => Map.unmodifiable({for (var left = reader.count(); left > 0; --left) _key.read(reader): _value.read(reader)});

  @override
  void write(Writer writer, Map<K, V> value) {
    writer.uint32(value.length);

    for (final MapEntry(:key, :value) in value.entries) {
      _key.write(writer, key);
      _value.write(writer, value);
    }
  }
}
