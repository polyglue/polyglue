import 'dart:io';
import 'dart:math';
import 'dart:typed_data';

Future<File> writeTone() async {
  const rate = 8000;
  const samples = rate ~/ 2;
  final bytes = ByteData(44 + samples * 2);
  final raw = bytes.buffer.asUint8List();
  raw.setAll(0, 'RIFF'.codeUnits);
  bytes.setUint32(4, 36 + samples * 2, Endian.little);
  raw.setAll(8, 'WAVEfmt '.codeUnits);
  bytes.setUint32(16, 16, Endian.little);
  bytes.setUint16(20, 1, Endian.little);
  bytes.setUint16(22, 1, Endian.little);
  bytes.setUint32(24, rate, Endian.little);
  bytes.setUint32(28, rate * 2, Endian.little);
  bytes.setUint16(32, 2, Endian.little);
  bytes.setUint16(34, 16, Endian.little);
  raw.setAll(36, 'data'.codeUnits);
  bytes.setUint32(40, samples * 2, Endian.little);

  for (var sample = 0; sample < samples; sample++) {
    final amplitude = (sin(2 * pi * 440 * sample / rate) * 1024).round();
    bytes.setInt16(44 + sample * 2, amplitude, Endian.little);
  }

  final directory = await Directory.systemTemp.createTemp('polyglue-audio-');
  try {
    return await File.fromUri(directory.uri.resolve('tone.wav')).writeAsBytes(raw);
  } catch (_) {
    await directory.delete(recursive: true);
    rethrow;
  }
}
