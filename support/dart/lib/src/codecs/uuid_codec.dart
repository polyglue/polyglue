import 'dart:typed_data';

import '../bridge/reader.dart';
import '../bridge/writer.dart';
import 'codec.dart';

/// A uuid as its canonical lowercase text, so equal identifiers are equal strings and work as set and map keys.
final class UuidCodec extends Codec<String> {
  const UuidCodec();

  static final _canonical = RegExp(r'^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$');

  @override
  String read(Reader reader) {
    final digits = reader.take(16).map((byte) => byte.toRadixString(16).padLeft(2, '0')).join();
    return '${digits.substring(0, 8)}-${digits.substring(8, 12)}-${digits.substring(12, 16)}-${digits.substring(16, 20)}-${digits.substring(20)}';
  }

  @override
  void write(Writer writer, String value) {
    if (!_canonical.hasMatch(value)) {
      throw ArgumentError.value(value, 'uuid', 'Expected a canonical lowercase uuid');
    }

    final digits = value.replaceAll('-', '');
    writer.append(Uint8List.fromList([for (var index = 0; index < 32; index += 2) int.parse(digits.substring(index, index + 2), radix: 16)]));
  }
}
