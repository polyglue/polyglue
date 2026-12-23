import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_bytes.dart';
import 'dart_recorder.dart';

/// Lends and shares bytes with a partner from Dart and records each passed case.
final class DartBufferConsumer {
  DartBufferConsumer(this.partner, String provider) : recorder = DartRecorder(provider);

  final BufferPartner partner;
  final DartRecorder recorder;

  Future<void> verify() async {
    _verifyViews();
    await _verifyRetention();
    _verifyCopies();
    _verifyRelease();
  }

  void _verifyViews() {
    final data = DartBytes.create(3, 100);
    _requireBorrowed(partner.checksum(data) == 5250, 'data-view.scoped-view');
    _requireBorrowed(!partner.readsOldView(), 'data-view.rejected-escape');
    partner.advance(data);
    final advanced = DartBytes.are(data, 4, 100);
    final slice = data.slice(0, 4);
    final refused = DartRecorder.failure(() => partner.advance(data)) == PolyGlueStatus.invalidState && DartBytes.are(data, 4, 100);
    slice.release();
    partner.advance(data);
    _requireBorrowed(advanced && refused && DartBytes.are(data, 5, 100), 'mutable-data-view.mutation-exclusivity');
  }

  // The call starts at once and takes its own reference, so the caller releases the bytes while it runs.
  Future<void> _verifyRetention() async {
    final data = DartBytes.create(3, 100);
    final sum = partner.sumWhenOpen(data);
    data.release();
    partner.open();
    _requireOwned(await sum == 5250, 'async-retention');
    final whole = DartBytes.create(3, 100);
    partner.keepSlice(whole, 10, 20);
    whole.release();
    _requireOwned(DartBytes.are(partner.kept(), 13, 20), 'retained-slice');
    partner.drop();
  }

  void _verifyCopies() {
    final data = DartBytes.create(3, 100);
    final (before, _) = PolyGlueData.copyCount();
    partner.keep(data);
    final returned = partner.kept();
    final (shared, _) = PolyGlueData.copyCount();
    final copy = PolyGlueData.copyOf(DartBytes.range(7, 3));
    final (after, _) = PolyGlueData.copyCount();
    _requireOwned(shared == before && after == before + 1 && DartBytes.are(returned, 3, 100) && DartBytes.are(copy, 7, 3), 'copy-count');
    partner.drop();
  }

  void _verifyRelease() {
    final created = partner.create(40, 16);
    final data = DartBytes.create(3, 100);
    partner.keep(data);
    final shared = DartRecorder.failure(() => data.write(DartBytes.range(60, 100)));
    partner.drop();
    data.write(DartBytes.range(60, 100));
    _requireOwned(DartBytes.are(created, 40, 16) && shared == PolyGlueStatus.invalidState && DartBytes.are(data, 60, 100), 'owner-release');
    final before = Roster.freedCount();
    final tracked = Roster.trackedData();
    partner.keep(tracked);
    tracked.release();
    final held = Roster.freedCount() == before;
    partner.drop();
    _requireOwned(held && Roster.freedCount() == before + 1, 'teardown');
  }

  void _requireBorrowed(bool condition, String name) => recorder.require(condition, 'buffers.$name', 'borrowed-data');

  void _requireOwned(bool condition, String name) => recorder.require(condition, 'buffers.data-ref.$name', 'owned-data');
}
