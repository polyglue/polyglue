import '../bridge/failure.dart';
import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A type of the app that an adapter of the app converts to the type of the IDL and back.
base class ExternalCodec<T, V> extends Codec<T> {
  const ExternalCodec(this._representation, this._write, this._read);

  final Codec<V> _representation;
  final V Function(T value) _write;
  final T Function(V representation) _read;

  @override
  T read(Reader reader) {
    final representation = _representation.read(reader);
    return Failure.converting(() => _read(representation));
  }

  @override
  void write(Writer writer, T value) => _representation.write(writer, Failure.converting(() => _write(value)));
}
