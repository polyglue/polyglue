part of 'dart_bridge.dart';

final class DartByteValues {
  DartByteValues._(this._bridge, this._values);

  final DartBridge _bridge;
  final Pointer<PolyGlueByteValues> _values;
  Pointer<PolyGlueBytesView> _scratch = nullptr;

  void writeBytes(int index, Uint8List value) {
    _allocate(index, value.length).setAll(0, value);
  }

  void writeArray<T>(int index, ScalarArray<T> codec, T value, PolyGlueStatus invalid) {
    codec.write(value, _allocate(index, codec.byteLength(value)), invalid);
  }

  T readArray<T>(int index, ScalarArray<T> codec) {
    final bytes = _read(index);
    if (bytes.length % codec.width != 0) {
      throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
    }
    return codec.read(bytes);
  }

  void writeText(int index, String value, PolyGlueStatus invalid) {
    final size = textByteLength(value, invalid, maxValueBytes);
    writeUtf8(value, _allocate(index, size), invalid);
  }

  Uint8List readBytes(int index) => Uint8List.fromList(_read(index));

  String readText(int index) => readUtf8(_read(index));

  void writeList<T>(int index, ValueList<T> codec, List<T> value, PolyGlueStatus invalid) {
    codec.encode(value, invalid, (size) => _allocate(index, size));
  }

  List<T> readList<T>(int index, ValueList<T> codec) {
    return codec.read(_read(index));
  }

  Uint8List _allocate(int index, int size) {
    if (size > maxValueBytes) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    final output = _descriptor();
    PolyGlueError.check(_bridge._allocateValue(_values, index, size, output));
    return _view(output);
  }

  Uint8List _read(int index) {
    final output = _descriptor();
    PolyGlueError.check(_bridge._readValue(_values, index, output));
    return _view(output);
  }

  Pointer<PolyGlueBytesView> _descriptor() {
    if (_scratch == nullptr) {
      _scratch = _bridge._allocateBytes(sizeOf<PolyGlueBytesView>()).cast<PolyGlueBytesView>();
    }

    return _scratch;
  }

  Uint8List _view(Pointer<PolyGlueBytesView> output) {
    final size = output.ref.size;
    return size == 0 ? Uint8List(0) : output.ref.data.asTypedList(size);
  }

  void _close() {
    if (_scratch != nullptr) {
      _bridge._free(_scratch.cast());
    }
  }
}
