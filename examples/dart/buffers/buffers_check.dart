import 'dart:typed_data';

import 'package:darkroom/darkroom.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

bool same(Uint8List actual, List<int> expected) {
  if (actual.length != expected.length) {
    return false;
  }

  for (var index = 0; index < expected.length; ++index) {
    if (actual[index] != expected[index]) {
      return false;
    }
  }

  return true;
}

Future<void> main() async {
  try {
    final darkroom = Darkroom.create();

    // Only the explicit copy copies bytes. Views and references lend the same storage.
    final (copiesBefore, _) = PolyGlueData.copyCount();
    final photo = PolyGlueData.copyOf(Uint8List.fromList([1, 2, 3, 4, 5, 6]));
    check(PolyGlueData.copyCount().$1 == copiesBefore + 1, 'copyOf copies once');
    check(photo.size == 6, 'The photo has six bytes');

    check(darkroom.checksum(photo) == 21, 'C++ reads the view in place');
    darkroom.invert(photo);
    check(same(photo.toBytes(), [254, 253, 252, 251, 250, 249]), 'C++ writes the mutable view in place');
    check(darkroom.checksum(photo.slice(4, 2)) == 499, 'A slice lends a range of the same storage');

    // C++ keeps a shared reference to the same storage, which nobody may write while it is shared.
    darkroom.keep(photo);
    final kept = darkroom.kept();
    check(same(kept.toBytes(), [254, 253, 252, 251, 250, 249]), 'The kept reference shares the storage');

    try {
      darkroom.invert(photo);
      check(false, 'A shared photo cannot be written');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.invalidState, 'A write to shared storage reports an invalid state');
    }
    check(PolyGlueData.copyCount().$1 == copiesBefore + 1, 'No call copied the bytes');

    final blank = darkroom.blank(3);
    check(same(blank.toBytes(), [0, 0, 0]), 'A returned DataRef is zero filled');

    // Releasing one reference leaves the storage alive for the others, and a later use fails with a stale handle.
    photo.release();
    photo.release();
    check(kept.size == 6, 'The kept reference outlives the released one');

    try {
      darkroom.checksum(photo);
      check(false, 'A released photo fails');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.staleHandle, 'A released photo reports a stale handle');
    }

    try {
      photo.slice(0, 1);
      check(false, 'A released photo cannot be sliced');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.staleHandle, 'A released slice reports a stale handle');
    }

    print('Dart buffers passed');
  } finally {
    await PolyGlue.close();
  }
}
