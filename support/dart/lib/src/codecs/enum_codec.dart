import '../bridge/reader.dart';
import '../bridge/writer.dart';
import '../polyglue_error.dart';
import '../polyglue_status.dart';
import 'codec.dart';

/// An enum, which crosses as the number the IDL gives each value.
abstract class EnumCodec<T extends Enum> extends Codec<T> {
  const EnumCodec(this.values);

  final List<T> values;

  int rawValue(T value);

  @override
  T read(Reader reader) {
    final raw = reader.int32();
    return values.firstWhere((value) => rawValue(value) == raw, orElse: () => throw const PolyGlueError(PolyGlueStatus.invalidDescriptor));
  }

  @override
  void write(Writer writer, T value) => writer.uint32(rawValue(value));
}
