import '../../data_class.dart';
import '../bridge/reader.dart';
import '../bridge/writer.dart';
import '../polyglue_error.dart';
import '../polyglue_status.dart';
import 'codec.dart';

/// A variant, which crosses as the position of its case and the value of that case when it has one.
abstract class VariantCodec<T extends DataClass> extends Codec<T> {
  const VariantCodec();

  /// The type of the value of each case, or null for a case without one.
  List<Codec<Object?>?> get cases;

  int indexOf(T value);

  T create(int index, dynamic value);

  @override
  T read(Reader reader) {
    final index = reader.uint32();
    final codecs = cases;
    return index < codecs.length ? create(index, codecs[index]?.read(reader)) : throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
  }

  @override
  void write(Writer writer, T value) {
    final index = indexOf(value);
    writer.uint32(index);
    writer.nested(() => cases[index]?.write(writer, value.props.single));
  }
}
