import '../bridge/reader.dart';
import '../bridge/ticket_kind.dart';
import '../bridge/writer.dart';
import '../polyglue_data.dart';
import 'codec.dart';

/// A shared buffer, which each side keeps with an owner of its own.
final class DataCodec extends Codec<PolyGlueData> {
  const DataCodec();

  @override
  PolyGlueData read(Reader reader) => PolyGlueData.own(reader.bridge.host.retain(TicketKind.data, reader.take(32)));

  @override
  void write(Writer writer, PolyGlueData value) => writer.keep(value.ticket);
}
