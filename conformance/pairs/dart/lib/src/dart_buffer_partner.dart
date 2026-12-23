import 'dart:typed_data';

import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_bytes.dart';
import 'dart_gate.dart';
import 'dart_recorder.dart';

/// The partner that Dart implements for views and shared bytes.
final class DartBufferPartner implements BufferPartner {
  final _gate = DartGate();
  PolyGlueData? _view;
  PolyGlueData? _stored;

  @override
  int checksum(PolyGlueData data) {
    _view = data;
    return DartBytes.sum(data);
  }

  @override
  bool readsOldView() => DartRecorder.failure(_present(_view).toBytes) != PolyGlueStatus.staleHandle;

  @override
  void advance(PolyGlueData data) => data.write(Uint8List.fromList([for (final value in data.toBytes()) value + 1]));

  @override
  void keep(PolyGlueData data) {
    drop();
    _stored = data;
  }

  @override
  void keepSlice(PolyGlueData data, int offset, int length) {
    drop();
    _stored = data.slice(offset, length);
    data.release();
  }

  @override
  PolyGlueData kept() => _present(_stored);

  @override
  void drop() {
    _stored?.release();
    _stored = null;
  }

  @override
  PolyGlueData create(int first, int size) {
    keep(DartBytes.create(first, size));
    return kept();
  }

  @override
  Future<int> sumWhenOpen(PolyGlueData data) async {
    await _gate.passed();
    final sum = DartBytes.sum(data);
    data.release();
    return sum;
  }

  @override
  void open() => _gate.open();

  static PolyGlueData _present(PolyGlueData? data) => data ?? (throw StateError('The Dart partner holds no bytes'));
}
