import '../bridge/reader.dart';
import '../bridge/writer.dart';
import '../void_result.dart';
import 'codec.dart';

final class VoidResultCodec<E> extends Codec<VoidResult<E>> {
  const VoidResultCodec(this._error);

  final Codec<E> _error;

  @override
  VoidResult<E> read(Reader reader) => reader.flag() ? VoidResult.failure(_error.read(reader)) : VoidResult.success();

  @override
  void write(Writer writer, VoidResult<E> value) {
    writer.uint8(value.isSuccess ? 0 : 1);

    if (!value.isSuccess) {
      _error.write(writer, value.error);
    }
  }
}
