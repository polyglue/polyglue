part of 'dart_bridge.dart';

final class DartByteValues {
  DartByteValues._(this._bridge, this._values);

  final DartBridge _bridge;
  final Pointer<PgByteValues> _values;
  Pointer<PgBytesView> _scratch = nullptr;
  static const _maxSize = 64 * 1024 * 1024;

  void writeBytes(int index, Uint8List value) {
    _allocate(index, value.length).setAll(0, value);
  }

  void writeArray<T>(int index, ScalarArray<T> codec, T value, int invalid) {
    codec.write(value, _allocate(index, codec.byteLength(value)), invalid);
  }

  T readArray<T>(int index, ScalarArray<T> codec) {
    final bytes = _read(index);
    if (bytes.length % codec.width != 0) {
      throw const PolyGlueError(2);
    }
    return codec.read(bytes);
  }

  void writeText(int index, String value, int invalid) {
    var size = 0;
    for (final scalar in _scalars(value, invalid)) {
      size += scalar < 0x80
          ? 1
          : scalar < 0x800
          ? 2
          : scalar < 0x10000
          ? 3
          : 4;
      if (size > _maxSize) {
        throw const PolyGlueError(10);
      }
    }

    final data = _allocate(index, size);
    var offset = 0;

    for (final scalar in _scalars(value, invalid)) {
      if (scalar < 0x80) {
        data[offset++] = scalar;
      } else if (scalar < 0x800) {
        data[offset++] = 0xc0 | (scalar >> 6);
        data[offset++] = 0x80 | (scalar & 0x3f);
      } else {
        if (scalar > 0xffff) {
          data[offset++] = 0xf0 | (scalar >> 18);
          data[offset++] = 0x80 | ((scalar >> 12) & 0x3f);
        } else {
          data[offset++] = 0xe0 | (scalar >> 12);
        }

        data[offset++] = 0x80 | ((scalar >> 6) & 0x3f);
        data[offset++] = 0x80 | (scalar & 0x3f);
      }
    }
  }

  Uint8List readBytes(int index) => Uint8List.fromList(_read(index));

  String readText(int index) {
    final data = _read(index);
    var start = 0;

    while (start + 3 <= data.length && data[start] == 0xef && data[start + 1] == 0xbb && data[start + 2] == 0xbf) {
      start += 3;
    }

    try {
      final text = const Utf8Decoder().convert(data, start);
      return start == 0 ? text : '\uFEFF' * (start ~/ 3) + text;
    } on FormatException {
      throw const PolyGlueError(2);
    }
  }

  Uint8List _allocate(int index, int size) {
    if (size > _maxSize) {
      throw const PolyGlueError(10);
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

  Pointer<PgBytesView> _descriptor() {
    if (_scratch == nullptr) {
      _scratch = _bridge._allocateBytes(sizeOf<PgBytesView>()).cast<PgBytesView>();
    }

    return _scratch;
  }

  Uint8List _view(Pointer<PgBytesView> output) {
    final size = output.ref.size;
    return size == 0 ? Uint8List(0) : output.ref.data.asTypedList(size);
  }

  void _close() {
    if (_scratch != nullptr) {
      _bridge._free(_scratch.cast());
    }
  }

  static Iterable<int> _scalars(String text, int invalid) sync* {
    for (var i = 0; i < text.length; ++i) {
      final first = text.codeUnitAt(i);

      if (first < 0xd800 || first > 0xdfff) {
        yield first;
        continue;
      }

      if (first > 0xdbff || ++i == text.length) {
        throw PolyGlueError(invalid);
      }

      final second = text.codeUnitAt(i);
      if (second < 0xdc00 || second > 0xdfff) {
        throw PolyGlueError(invalid);
      }

      yield 0x10000 + ((first - 0xd800) << 10) + second - 0xdc00;
    }
  }
}
