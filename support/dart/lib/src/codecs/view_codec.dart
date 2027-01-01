import '../bridge/reader.dart';
import '../bridge/writer.dart';
import '../polyglue_data.dart';
import 'codec.dart';

/// The bytes of a buffer that the caller lends for one call. A Dart implementation that keeps the buffer finds a stale handle after the call.
final class ViewCodec extends Codec<PolyGlueData> {
  const ViewCodec({required this.writable});

  final bool writable;

  @override
  PolyGlueData read(Reader reader) => PolyGlueData.own(reader.borrow(writable: writable));

  @override
  void write(Writer writer, PolyGlueData value) => writer.view(value.ticket, writable: writable);
}
