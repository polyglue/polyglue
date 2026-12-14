import 'dart:typed_data';

import 'bytes_view_size.dart' if (dart.library.js_interop) 'bytes_view_size_web.dart';
import 'polyglue_error.dart';
import 'text_values.dart';
import 'value_limits.dart';

typedef _PreparedList<T> = ({List<T> items, Uint32List lengths, int size});

final class ValueList<T> {
  const ValueList(this._measure, this._copy, this._write, this._read);

  final int Function(T value, PolyGlueStatus invalid, int limit) _measure;
  final T Function(T value) _copy;
  final void Function(T value, Uint8List bytes, PolyGlueStatus invalid) _write;
  final T Function(Uint8List bytes) _read;

  static const _wordBytes = 8;
  static final _maxCount = maxValueBytes ~/ bytesViewSize;

  List<T> snapshot(List<T> values) => List<T>.unmodifiable(_prepare(values, PolyGlueStatus.invalidArgument).items);

  _PreparedList<T> _prepare(List<T> values, PolyGlueStatus invalid) {
    final count = values.length;
    if (count > _maxCount) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    var size = (count + 1) * _wordBytes;
    final lengths = Uint32List(count);
    final items = List<T>.generate(count, (index) {
      final item = values[index];
      final length = _measure(item, invalid, maxValueBytes - size);
      lengths[index] = length;
      size += length;
      return _copy(item);
    }, growable: false);

    return (items: items, lengths: lengths, size: size);
  }

  void encode(List<T> values, PolyGlueStatus invalid, Uint8List Function(int size) allocate) {
    final value = _prepare(values, invalid);
    final bytes = allocate(value.size);
    final table = ByteData.sublistView(bytes);
    final count = value.items.length;
    final payloadStart = (count + 1) * _wordBytes;
    var end = 0;
    table.setUint64(0, count, Endian.little);

    for (var index = 0; index < count; ++index) {
      final length = value.lengths[index];
      final target = Uint8List.sublistView(bytes, payloadStart + end, payloadStart + end + length);
      _write(value.items[index], target, invalid);
      end += length;
      table.setUint64((index + 1) * _wordBytes, end, Endian.little);
    }
  }

  List<T> read(Uint8List bytes) {
    if (bytes.length < _wordBytes) {
      throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
    }

    final table = ByteData.sublistView(bytes);
    final count = table.getUint64(0, Endian.little);
    if (count < 0 || count > _maxCount) {
      throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
    }

    final payloadStart = (count + 1) * _wordBytes;
    final size = bytes.length - payloadStart;
    if (size < 0) {
      throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
    }

    var start = 0;
    final values = List<T>.generate(count, (index) {
      final end = table.getUint64((index + 1) * _wordBytes, Endian.little);
      if (end < start || end > size) {
        throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
      }

      final value = _read(Uint8List.sublistView(bytes, payloadStart + start, payloadStart + end));
      start = end;
      return value;
    }, growable: false);

    if (start != size) {
      throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
    }

    return List<T>.unmodifiable(values);
  }
}

const textList = ValueList<String>(textByteLength, _identityText, writeUtf8, readUtf8);
const byteList = ValueList<Uint8List>(_byteLength, _copyBytes, _writeBytes, _copyBytes);

String _identityText(String value) => value;

int _byteLength(Uint8List value, PolyGlueStatus invalid, int limit) {
  if (value.length > limit) {
    throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
  }

  return value.length;
}

Uint8List _copyBytes(Uint8List value) => Uint8List.fromList(value).asUnmodifiableView();

void _writeBytes(Uint8List value, Uint8List output, PolyGlueStatus invalid) => output.setAll(0, value);
