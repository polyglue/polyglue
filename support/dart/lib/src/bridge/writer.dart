import 'dart:convert';
import 'dart:math';
import 'dart:typed_data';

import '../codecs/codec.dart';
import '../native/words.dart' if (dart.library.js_interop) '../web/words.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import 'bridge.dart';
import 'failure.dart';
import 'ticket.dart';

/// Writes the values of a call to one block of bytes, and keeps the tickets the block names until the call returned.
final class Writer {
  Writer(this.bridge);

  /// Gives the block of one value to [use].
  static R encode<R>(Bridge bridge, Codec<Object?> codec, Object? value, R Function(Uint8List bytes) use) {
    final writer = Writer(bridge);

    try {
      codec.write(writer, value);
      return writer.lend(use);
    } finally {
      writer.close();
    }
  }

  /// Gives the result of a Dart implementation to native code. A value that does not fit its type is a fault of the implementation and not of its caller.
  static R encodeResult<R>(Bridge bridge, Codec<Object?> codec, Object? value, R Function(Uint8List bytes) use) {
    try {
      return encode(bridge, codec, value, use);
    } on PolyGlueError catch (error) {
      throw error.status == PolyGlueStatus.invalidArgument ? PolyGlueError(PolyGlueStatus.invalidDescriptor, error.details) : error;
    } on ArgumentError catch (error) {
      throw PolyGlueError(PolyGlueStatus.invalidDescriptor, PolyGlueErrorDetails('', 'provider', Failure.message(error)));
    }
  }

  static const _firstCapacity = 256;
  static const _maximumDepth = 256;

  final Bridge bridge;
  final _owned = <Ticket>[];
  final _moved = <Ticket>[];
  final _kept = <Ticket>[];
  final _views = <({int offset, Ticket data, bool writable})>[];
  Uint8List _bytes = Uint8List(_firstCapacity);
  late ByteData _data = ByteData.sublistView(_bytes);
  int _size = 0;
  int _depth = 0;

  void uint8(int value) {
    final offset = _grow(1);
    _data.setUint8(offset, value);
  }

  void uint16(int value) {
    final offset = _grow(2);
    _data.setUint16(offset, value, Endian.host);
  }

  void uint32(int value) {
    final offset = _grow(4);
    _data.setUint32(offset, value, Endian.host);
  }

  void float32(double value) {
    final offset = _grow(4);
    _data.setFloat32(offset, value, Endian.host);
  }

  void float64(double value) {
    final offset = _grow(8);
    _data.setFloat64(offset, value, Endian.host);
  }

  void int64(BigInt value) {
    final offset = _grow(8);
    Words.write(_data, offset, value);
  }

  /// A 64-bit number that a Dart int of the native integer profile holds.
  void word(int value) {
    final offset = _grow(8);
    _data.setInt64(offset, value, Endian.host);
  }

  /// Writes [value] times [factor] plus [rest] as a signed 64-bit number.
  void multiplied(int value, int factor, [int rest = 0]) {
    final offset = _grow(8);
    Words.writeMultiplied(_data, offset, value, factor, rest);
  }

  void append(Uint8List bytes) {
    final start = _grow(bytes.length);
    _bytes.setAll(start, bytes);
  }

  void text(String value) {
    _checkText(value);
    final bytes = utf8.encode(value);
    uint32(bytes.length);
    append(bytes);
  }

  /// Writes a ticket that another object keeps.
  void keep(Ticket ticket) {
    append(ticket.token);
    _kept.add(ticket);
  }

  /// Writes a ticket made for this block, which is released once the call returned.
  void give(Ticket ticket) {
    _owned.add(ticket);
    append(ticket.token);
  }

  /// Writes a ticket that moves to native code with the block.
  void move(Ticket ticket) {
    _moved.add(ticket);
    append(ticket.token);
  }

  /// Leaves room for a view of a buffer, whose address is known only during the call.
  void view(Ticket data, {required bool writable}) => _views.add((offset: _grow(16), data: data, writable: writable));

  /// Writes the members of a record or a variant. A value that holds itself fails before the stack ends.
  void nested(void Function() write) {
    if (_depth == _maximumDepth) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    ++_depth;
    write();
    --_depth;
  }

  /// Gives the block to one call, inside which every lent buffer has its address.
  R lend<R>(R Function(Uint8List bytes) use) {
    final result = _lend(0, use);

    for (final ticket in _moved) {
      ticket.surrender();
    }

    _moved.clear();
    return result;
  }

  R _lend<R>(int index, R Function(Uint8List bytes) use) {
    if (index == _views.length) {
      return use(Uint8List.sublistView(_bytes, 0, _size));
    }

    final (:offset, :data, :writable) = _views[index];

    R open(Uint8List view) {
      _bytes.setAll(offset, view);
      return _lend(index + 1, use);
    }

    return bridge.host.borrowData(data, open, writable: writable);
  }

  /// Releases the tickets made for the block and the ones a failed call left here. The list of the kept ones holds them in memory until now.
  void close() {
    for (final ticket in _owned.followedBy(_moved)) {
      ticket.release();
    }

    _owned.clear();
    _moved.clear();
    _kept.clear();
  }

  // Makes room for the next bytes and returns their place. A larger block replaces the bytes and the data, so both are read after it.
  int _grow(int size) {
    final start = _size;
    _size += size;

    if (_size > _bytes.length) {
      final larger = Uint8List(max(_size, _bytes.length * 2))..setAll(0, Uint8List.sublistView(_bytes, 0, start));
      _bytes = larger;
      _data = ByteData.sublistView(larger);
    }

    return start;
  }

  // The encoder replaces half of a surrogate pair without a word, and such a text has no UTF-8 form.
  static void _checkText(String value) {
    for (var index = 0; index < value.length; ++index) {
      final unit = value.codeUnitAt(index);

      if (unit & 0xf800 != 0xd800) {
        continue;
      }

      final paired = unit < 0xdc00 && index + 1 < value.length && value.codeUnitAt(++index) & 0xfc00 == 0xdc00;

      if (!paired) {
        throw const PolyGlueError(PolyGlueStatus.invalidArgument);
      }
    }
  }
}
