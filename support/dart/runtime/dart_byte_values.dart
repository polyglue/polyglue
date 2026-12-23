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

  /// Packs [items] into one byte value in the layout of polyglue::detail::RecordListWords: the count, then each element's words and the size and bytes of each of its byte slots, with an absent slot as the largest word.
  void writeRecords<T>(int index, RecordListCodec<T> codec, List<T> items) {
    final packed = BytesBuilder(copy: false);
    final word = ByteData(8);

    void append(int value) {
      word.setInt64(0, value, Endian.little);
      packed.add(Uint8List.fromList(word.buffer.asUint8List()));
    }

    append(items.length);
    final words = _bridge._allocateBytes(8 * codec.width).cast<Uint64>();

    try {
      for (final item in items) {
        for (var at = 0; at < codec.width; ++at) {
          words[at] = 0;
        }

        _bridge._withValues(codec.slots.isEmpty ? 0 : codec.width, (values) {
          codec.write(item, words, values);

          for (var at = 0; at < codec.width; ++at) {
            append(words[at]);
          }

          for (final slot in codec.slots) {
            final bytes = values._find(slot);

            if (bytes == null) {
              append(-1);
              continue;
            }

            append(bytes.length);
            packed.add(Uint8List.fromList(bytes));
          }
        });

        if (packed.length > maxValueBytes) {
          throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
        }
      }
    } finally {
      _bridge._free(words.cast());
    }

    final bytes = packed.takeBytes();
    _allocate(index, bytes.length).setAll(0, bytes);
  }

  /// Unpacks a list that native code packed in the layout of [writeRecords], and copies every element into Dart.
  List<T> readRecords<T>(int index, RecordListCodec<T> codec) {
    final packed = _read(index);
    final data = ByteData.sublistView(packed);
    var position = 0;

    int next() {
      if (packed.length - position < 8) {
        throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
      }

      final value = data.getInt64(position, Endian.little);
      position += 8;
      return value;
    }

    final count = next();

    if (count < 0 || count > (packed.length - position) ~/ (8 * codec.width)) {
      throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
    }

    final words = _bridge._allocateBytes(8 * codec.width).cast<Uint64>();

    try {
      final items = <T>[];

      for (var item = 0; item < count; ++item) {
        final start = position;

        for (var at = 0; at < codec.width; ++at) {
          words[at] = next();
        }

        final spans = <int, (int, int)>{};

        final value = _bridge._withValues(codec.slots.isEmpty ? 0 : codec.width, (values) {
          for (final slot in codec.slots) {
            final size = next();

            if (size == -1) {
              continue;
            }

            if (size < 0 || size > packed.length - position) {
              throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
            }

            values._allocate(slot, size).setAll(0, Uint8List.sublistView(packed, position, position + size));
            spans[slot] = (position, position + size);
            position += size;
          }

          try {
            return codec.read(words, values);
          } finally {
            // An owner Dart took over leaves cleared words in the element, which go back into the list, so native code releases only the others when a later part fails.
            if (codec.owners) {
              for (var at = 0; at < codec.width; ++at) {
                data.setInt64(start + 8 * at, words[at], Endian.little);
              }

              for (final MapEntry(key: slot, value: (from, to)) in spans.entries) {
                packed.setRange(from, to, values._read(slot));
              }
            }
          }
        });
        items.add(value);
      }

      if (position != packed.length) {
        throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
      }

      return List<T>.unmodifiable(items);
    } finally {
      _bridge._free(words.cast());
    }
  }

  Uint8List _allocate(int index, int size) {
    if (size > maxValueBytes) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    final output = _descriptor();
    PolyGlueError.check(_bridge._allocateValue(_values, index, size, output));
    return _view(output);
  }

  Uint8List? _find(int index) {
    final output = _descriptor();
    return _bridge._readValue(_values, index, output) == PolyGlueStatus.ok.code ? _view(output) : null;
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
