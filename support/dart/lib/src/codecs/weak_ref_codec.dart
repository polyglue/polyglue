import '../bridge/reader.dart';
import '../bridge/ticket_kind.dart';
import '../bridge/writer.dart';
import '../polyglue_weak_ref.dart';
import 'codec.dart';
import 'interface_codec.dart';

final class WeakRefCodec<T extends Object> extends Codec<PolyGlueWeakRef<T>> {
  const WeakRefCodec(this._target);

  final InterfaceCodec<T> _target;

  @override
  PolyGlueWeakRef<T> read(Reader reader) => PolyGlueWeakRef.own(reader.bridge.host.retain(TicketKind.weak, reader.take(32)), _target);

  @override
  void write(Writer writer, PolyGlueWeakRef<T> value) => writer.keep(value.ticket);
}
