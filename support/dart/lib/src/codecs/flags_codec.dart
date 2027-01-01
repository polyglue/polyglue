import '../../flags.dart';
import '../bridge/reader.dart';
import '../bridge/writer.dart';
import '../polyglue_error.dart';
import '../polyglue_status.dart';
import 'codec.dart';

/// Flags, which cross as their bits. A bit without a name fails.
final class FlagsCodec<T extends Flags<T>> extends Codec<T> {
  const FlagsCodec(this._create);

  final T Function(int bits) _create;

  @override
  T read(Reader reader) => _check(_create(reader.uint32()), PolyGlueStatus.invalidDescriptor);

  @override
  void write(Writer writer, T value) => writer.uint32(_check(value, PolyGlueStatus.invalidArgument).bits);

  T _check(T value, PolyGlueStatus failure) => value.bits & value.known == value.bits ? value : throw PolyGlueError(failure);
}
