import 'dart:typed_data';

import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// Bytes, or an array of numbers that Dart holds as one block, which crosses with one copy.
final class ArrayCodec<T extends TypedData> extends Codec<T> {
  const ArrayCodec(this._width, this._view);

  final int _width;
  final T Function(ByteBuffer buffer) _view;

  @override
  T read(Reader reader) => _view(reader.copy(reader.uint32() * _width).buffer);

  @override
  void write(Writer writer, T value) {
    writer.uint32(value.lengthInBytes ~/ _width);
    writer.append(Uint8List.sublistView(value));
  }

  static Uint8List uint8(ByteBuffer buffer) => buffer.asUint8List();
  static Int8List int8(ByteBuffer buffer) => buffer.asInt8List();
  static Uint16List uint16(ByteBuffer buffer) => buffer.asUint16List();
  static Int16List int16(ByteBuffer buffer) => buffer.asInt16List();
  static Uint32List uint32(ByteBuffer buffer) => buffer.asUint32List();
  static Int32List int32(ByteBuffer buffer) => buffer.asInt32List();
  static Int64List int64(ByteBuffer buffer) => buffer.asInt64List();
  static Float32List float32(ByteBuffer buffer) => buffer.asFloat32List();
  static Float64List float64(ByteBuffer buffer) => buffer.asFloat64List();
}
