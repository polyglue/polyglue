import 'dart:typed_data';

import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A float32, which takes the nearest value of a double. A finite value that is too large fails.
final class Float32Codec extends Codec<double> {
  const Float32Codec();

  static final _rounded = Float32List(1);

  @override
  double read(Reader reader) => reader.float32();

  @override
  void write(Writer writer, double value) {
    _rounded[0] = value;

    if (value.isFinite && _rounded[0].isInfinite) {
      throw RangeError('$value is outside the float32 range');
    }

    writer.float32(value);
  }
}
