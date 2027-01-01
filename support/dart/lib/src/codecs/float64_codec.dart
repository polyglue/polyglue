import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

final class Float64Codec extends Codec<double> {
  const Float64Codec();

  @override
  double read(Reader reader) => reader.float64();

  @override
  void write(Writer writer, double value) => writer.float64(value);
}
