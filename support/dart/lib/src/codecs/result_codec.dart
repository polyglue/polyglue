import '../bridge/reader.dart';
import '../bridge/writer.dart';
import '../result.dart';
import 'codec.dart';

final class ResultCodec<T, E> extends Codec<Result<T, E>> {
  const ResultCodec(this._value, this._error);

  final Codec<T> _value;
  final Codec<E> _error;

  @override
  Result<T, E> read(Reader reader) => reader.flag() ? Result.failure(_error.read(reader)) : Result.success(_value.read(reader));

  @override
  void write(Writer writer, Result<T, E> value) {
    writer.uint8(value.isSuccess ? 0 : 1);

    if (value.isSuccess) {
      _value.write(writer, value.value);
    } else {
      _error.write(writer, value.error);
    }
  }
}
