import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// An integer of up to 32 bits.
final class IntegerCodec extends Codec<int> {
  const IntegerCodec(this._minimum, this._maximum, this._read, this._write);

  final int _minimum;
  final int _maximum;
  final int Function(Reader reader) _read;
  final void Function(Writer writer, int value) _write;

  @override
  int read(Reader reader) => _read(reader);

  @override
  void write(Writer writer, int value) => _write(writer, RangeError.checkValueInInterval(value, _minimum, _maximum));

  static int readInt8(Reader reader) => reader.int8();
  static int readUint8(Reader reader) => reader.uint8();
  static int readInt16(Reader reader) => reader.int16();
  static int readUint16(Reader reader) => reader.uint16();
  static int readInt32(Reader reader) => reader.int32();
  static int readUint32(Reader reader) => reader.uint32();
  static void write8(Writer writer, int value) => writer.uint8(value);
  static void write16(Writer writer, int value) => writer.uint16(value);
  static void write32(Writer writer, int value) => writer.uint32(value);
}
