import '../bridge/reader.dart';
import '../bridge/stream_feed.dart';
import '../bridge/stream_pump.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A stream. Dart reads a native one with one listener, and a Dart stream feeds a native one when its reader asks for items.
final class StreamCodec<T> extends Codec<Stream<T>> {
  const StreamCodec(this._item);

  final Codec<T> _item;

  @override
  Stream<T> read(Reader reader) => StreamPump<T>(reader.bridge, reader.bridge.host.adopt(reader.take(32)), _item).stream;

  @override
  void write(Writer writer, Stream<T> value) => writer.move(StreamFeed<T>(writer.bridge, value, _item).source);
}
