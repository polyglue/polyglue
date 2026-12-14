import 'dart:typed_data';

/// A 128-bit identifier holding 16 bytes in network order.
final class PolyGlueUuid implements Comparable<PolyGlueUuid> {
  /// Copies [bytes], and throws an [ArgumentError] unless there are exactly 16.
  PolyGlueUuid.fromBytes(List<int> bytes) : _bytes = _checked(bytes);

  /// Parses the canonical 8-4-4-4-12 hexadecimal form in either letter case, and throws a [FormatException] for any other spelling.
  factory PolyGlueUuid.parse(String text) {
    final match = _canonical.firstMatch(text);

    if (match == null) {
      throw FormatException('Not a canonical uuid', text);
    }

    final digits = text.replaceAll('-', '');
    final bytes = Uint8List(16);

    for (var index = 0; index < 16; ++index) {
      bytes[index] = int.parse(digits.substring(index * 2, index * 2 + 2), radix: 16);
    }

    return PolyGlueUuid.fromBytes(bytes);
  }

  /// Decodes the two words native code sent: bytes 0 to 7 and then bytes 8 to 15, each most significant byte first.
  PolyGlueUuid.decode(int high, int low) : _bytes = Uint8List(16) {
    final data = ByteData.sublistView(_bytes);
    data.setInt64(0, high, Endian.big);
    data.setInt64(8, low, Endian.big);
  }

  final Uint8List _bytes;

  static final _canonical = RegExp(r'^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$');

  static Uint8List _checked(List<int> bytes) {
    if (bytes.length != 16 || bytes.any((byte) => byte < 0 || byte > 255)) {
      throw ArgumentError.value(bytes, 'bytes', 'A uuid has exactly 16 bytes');
    }

    return Uint8List.fromList(bytes);
  }

  /// A copy of the 16 network-order bytes.
  Uint8List get bytes => Uint8List.fromList(_bytes);

  /// The first word native code reads: bytes 0 to 7, most significant byte first.
  int get high => ByteData.sublistView(_bytes).getInt64(0, Endian.big);

  /// The second word native code reads: bytes 8 to 15, most significant byte first.
  int get low => ByteData.sublistView(_bytes).getInt64(8, Endian.big);

  @override
  int compareTo(PolyGlueUuid other) {
    for (var index = 0; index < 16; ++index) {
      final order = _bytes[index].compareTo(other._bytes[index]);

      if (order != 0) {
        return order;
      }
    }

    return 0;
  }

  @override
  bool operator ==(Object other) => other is PolyGlueUuid && compareTo(other) == 0;

  @override
  int get hashCode => Object.hashAll(_bytes);

  /// The canonical lowercase text form.
  @override
  String toString() {
    final hex = _bytes.map((byte) => byte.toRadixString(16).padLeft(2, '0')).join();
    return '${hex.substring(0, 8)}-${hex.substring(8, 12)}-${hex.substring(12, 16)}-${hex.substring(16, 20)}-${hex.substring(20)}';
  }
}
