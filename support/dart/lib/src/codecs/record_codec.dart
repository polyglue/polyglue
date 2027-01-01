import '../../data_class.dart';
import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A record, which crosses as its fields in the order of the IDL.
abstract class RecordCodec<T extends DataClass> extends Codec<T> {
  const RecordCodec();

  List<Codec<Object?>> get fields;

  T create(List<dynamic> values);

  @override
  T read(Reader reader) => create([for (final field in fields) field.read(reader)]);

  @override
  void write(Writer writer, T value) {
    final codecs = fields;
    final values = value.props;

    writer.nested(() {
      for (var index = 0; index < codecs.length; ++index) {
        codecs[index].write(writer, values[index]);
      }
    });
  }
}
