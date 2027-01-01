import 'dart:convert';
import 'dart:typed_data';

import '../codecs/codec.dart';
import '../native/words.dart' if (dart.library.js_interop) '../web/words.dart';
import '../polyglue_error.dart';
import '../polyglue_status.dart';
import 'bridge.dart';
import 'ticket.dart';

/// Reads the values of a call from the block of bytes that native code wrote. It copies what it reads, so nothing of the block is used later.
final class Reader {
  Reader(this.bridge, this._bytes) : _data = ByteData.sublistView(_bytes);

  /// Reads a block that holds one value.
  static T decode<T>(Bridge bridge, Uint8List bytes, Codec<T> codec) {
    final reader = Reader(bridge, bytes);
    final value = codec.read(reader);
    reader.finish();
    return value;
  }

  static const _byteOrderMark = 0xfeff;

  final Bridge bridge;
  final Uint8List _bytes;
  final ByteData _data;
  final _loans = <Ticket>[];
  int _position = 0;

  int uint8() => _data.getUint8(_advance(1));
  int int8() => _data.getInt8(_advance(1));
  int uint16() => _data.getUint16(_advance(2), Endian.host);
  int int16() => _data.getInt16(_advance(2), Endian.host);
  int uint32() => _data.getUint32(_advance(4), Endian.host);
  int int32() => _data.getInt32(_advance(4), Endian.host);
  double float32() => _data.getFloat32(_advance(4), Endian.host);
  double float64() => _data.getFloat64(_advance(8), Endian.host);
  BigInt int64() => Words.readSigned(_data, _advance(8));
  BigInt uint64() => Words.readUnsigned(_data, _advance(8));

  /// A 64-bit number that a Dart int of the native integer profile holds.
  int word() => _data.getInt64(_advance(8), Endian.host);

  /// A signed 64-bit number divided by [divisor], rounded down, and the rest.
  (int, int) divided(int divisor) => Words.readDivided(_data, _advance(8), divisor);

  bool flag() => switch (uint8()) {
    0 => false,
    1 => true,
    _ => throw const PolyGlueError(PolyGlueStatus.invalidDescriptor),
  };

  /// The number of items that follow. Each takes at least one byte, so a wrong count fails before memory is reserved for it.
  int count() {
    final count = uint32();
    _require(count <= _bytes.length - _position);
    return count;
  }

  /// The next bytes of the block itself.
  Uint8List take(int size) {
    final start = _advance(size);
    return Uint8List.sublistView(_bytes, start, start + size);
  }

  /// A copy of bytes that has the alignment every typed list needs.
  Uint8List copy(int size) => Uint8List.fromList(take(size));

  String text() {
    final bytes = take(uint32());

    // The decoder drops the first byte order mark, which is part of the text here.
    final marked = bytes.length >= 3 && bytes[0] == 0xef && bytes[1] == 0xbb && bytes[2] == 0xbf;

    try {
      final text = utf8.decode(bytes);
      return marked ? String.fromCharCode(_byteOrderMark) + text : text;
    } on FormatException {
      throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
    }
  }

  /// Keeps a buffer its caller lends until the call returns.
  Ticket borrow({required bool writable}) {
    final loan = bridge.host.lendData(take(16), writable: writable);
    _loans.add(loan);
    return loan;
  }

  void finish() => _require(_position == _bytes.length);

  /// Ends the loans of the call.
  void close() {
    for (final loan in _loans) {
      bridge.host.revokeData(loan);
    }
  }

  int _advance(int size) {
    final start = _position;
    _require(size <= _bytes.length - start);
    _position = start + size;
    return start;
  }

  static void _require(bool condition) {
    if (!condition) {
      throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
    }
  }
}
