import 'dart:isolate';
import 'dart:typed_data';

import 'package:darkroom/darkroom.dart';

import 'closed_callers.dart';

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

// Keeps what C++ lends, so the check can prove a view ends with its call while a DataRef stays.
final class DartRetoucher implements Retoucher {
  final List<PolyGlueData> views = [];
  final List<PolyGlueData> kept = [];
  PolyGlueData? pinned;

  @override
  int measure(PolyGlueData photo) {
    views.add(photo);
    return photo.toBytes().fold(0, (sum, byte) => sum + byte);
  }

  @override
  void brighten(PolyGlueData photo) {
    photo.write(Uint8List.fromList([for (final byte in photo.toBytes()) byte + 10]));
  }

  @override
  void pin(PolyGlueData photo) {
    pinned = photo;
  }

  @override
  PolyGlueData print(int size) {
    final printed = PolyGlueData.allocate(size);
    printed.write(Uint8List.fromList([for (var index = 0; index < size; ++index) 7 + index]));
    return printed;
  }

  @override
  Proof frame(Proof proof) {
    kept.add(proof.photo);
    return Proof(PolyGlueData.copyOf(Uint8List.fromList([for (final byte in proof.photo.toBytes()) byte + 1])), '${proof.caption} framed');
  }

  @override
  List<PolyGlueData> gather(List<PolyGlueData> photos, PolyGlueData? extra) {
    kept.addAll(photos);
    return [?extra, ...photos.reversed];
  }

  @override
  Result<PolyGlueData, String> choose(PolyGlueData photo) {
    kept.add(photo);
    return Result.success(PolyGlueData.copyOf(Uint8List.fromList([for (final byte in photo.toBytes()) byte * 2])));
  }

  @override
  Map<String, PolyGlueData> shelve(Map<String, PolyGlueData> album) {
    kept.add(album['dusk']!);
    final noon = PolyGlueData.copyOf(Uint8List.fromList([7]));
    return {'dawn': album['dawn']!, 'noon': noon};
  }

  // The weak darkroom C++ passed to notice, which the retoucher keeps after the call without keeping the darkroom alive.
  PolyGlueWeakRef<Darkroom>? noticed;

  @override
  PolyGlueWeakRef<Darkroom> notice(PolyGlueWeakRef<Darkroom> darkroom) {
    noticed = darkroom;
    return darkroom;
  }

  @override
  PolyGlueWeakRef<Darkroom> pickSighted(Sighting sighting) => sighting.backup ?? sighting.target;

  @override
  Sighting redirect(PolyGlueWeakRef<Darkroom> darkroom, Sighting sighting) => Sighting('${sighting.name} redirected', darkroom, backup: sighting.target);

  @override
  List<PolyGlueWeakRef<Darkroom>> line(List<PolyGlueWeakRef<Darkroom>> darkrooms) => darkrooms.reversed.toList();

  @override
  Map<String, PolyGlueWeakRef<Darkroom>> rooms(Map<String, PolyGlueWeakRef<Darkroom>> rooms) => {
    for (final room in rooms.entries)
      if ('aeiou'.contains(room.key[0])) room.key: room.value,
  };

  @override
  Result<PolyGlueWeakRef<Darkroom>, String> first(List<PolyGlueWeakRef<Darkroom>> darkrooms) => darkrooms.isEmpty ? Result.failure('nobody') : Result.success(darkrooms.first);

  @override
  Crowd regroup(Crowd crowd) => Crowd(crowd.members.reversed.toList(), crowd.rooms, crowd.lead);

  @override
  Stream<PolyGlueWeakRef<Darkroom>> members(Crowd crowd) => Stream<PolyGlueWeakRef<Darkroom>>.fromIterable(crowd.members);

  @override
  Stream<Crowd> crowds(Crowd crowd) => Stream<Crowd>.value(Crowd(crowd.members.reversed.toList(), crowd.rooms, crowd.lead));

  @override
  Future<Crowd> regroupLater(PolyGlueWeakRef<Darkroom> lead, Crowd crowd) async {
    await Future<void>.delayed(Duration.zero);
    return Crowd(crowd.members.reversed.toList(), crowd.rooms, Result.success(lead));
  }
}

// Locks a weak darkroom and releases the strong reference at once, so the check never keeps the darkroom alive.
bool live(PolyGlueWeakRef<Darkroom> weak) {
  final locked = weak.lock();

  if (locked == null) {
    return false;
  }

  PolyGlue.release(locked);
  return true;
}

// Locks a weak darkroom and reads the first byte of the photo it keeps, which tells the darkrooms apart.
int keptBy(PolyGlueWeakRef<Darkroom> weak) {
  final locked = weak.lock();

  if (locked == null) {
    return -1;
  }

  final first = locked.kept().toBytes()[0];
  PolyGlue.release(locked);
  return first;
}

// A weak reference never keeps its darkroom alive. C++ keeps one, a Dart implementation receives and returns one, directly and inside a record and an optional, and every copy locks to null once the last owner is released.
// A C++ worker thread calls a Dart callback and a Dart implementation, and waits while the isolate answers on its event loop.
// A Dart retoucher that C++ keeps comes back as the same Dart object, directly, in a list, through a weak reference and from an async operation.
Future<void> verifyOwnImplementations() async {
  final darkroom = Darkroom.create();
  final retoucher = DartRetoucher();
  darkroom.hire(retoucher);
  check(identical(darkroom.hired(), retoucher), 'A Dart implementation returns as the same object');
  check(darkroom.hiredCrew().every((member) => identical(member, retoucher)), 'A list returns the same Dart implementation');
  check(identical(darkroom.hiredWeakly().lock(), retoucher), 'A weak reference locks to the same Dart implementation');
  check(identical(await darkroom.hiredLater(), retoucher), 'An async operation returns the same Dart implementation');
  PolyGlue.release(darkroom);
}

Future<void> verifyWorkerCalls() async {
  final darkroom = Darkroom.create();
  final frames = <int>[];
  final total = await darkroom.weighRoll(4, (frame) {
    frames.add(frame);
    return frame * 10;
  });
  check(total == 100 && frames.length == 4 && frames.last == 4, 'A C++ worker thread calls a Dart callback and uses each answer');

  try {
    await darkroom.weighRoll(2, (frame) => throw const PolyGlueError(PolyGlueStatus.invalidArgument));
    check(false, 'A failed Dart callback fails the async operation');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.invalidArgument, 'A Dart callback failure reaches the C++ worker thread with its status');
  }

  final measured = await darkroom.measureAside(DartRetoucher(), 3);
  check(measured == 21, 'A C++ worker thread calls a Dart implementation and receives its answer');
  final triple = await darkroom.scaleBy(3);
  check(triple(5) == 15, 'An async C++ operation returns a callback the Dart caller owns');
  check(await darkroom.weighMaybe(3, (frame) => frame) == 6 && await darkroom.weighMaybe(3, null) == -1, 'An async C++ operation takes an optional Dart callback');
  darkroom.orderWeigh(4);
  var weighed = -1;

  for (var tries = 0; tries < 1000 && weighed < 0; ++tries) {
    await Future<void>.delayed(const Duration(milliseconds: 1));
    weighed = darkroom.weighed();
  }

  check(weighed == 30, 'An async Dart implementation keeps a C++ callback past its first await');
  PolyGlue.release(darkroom);
}

Future<void> verifyWeakReferences(DartRetoucher retoucher) async {
  final room = Darkroom.create();
  final keeper = Darkroom.create();
  final other = Darkroom.create();
  room.keep(PolyGlueData.copyOf(Uint8List.fromList([1])));
  other.keep(PolyGlueData.copyOf(Uint8List.fromList([2])));
  final weak = PolyGlueWeakRef(room);
  check(live(weak), 'Dart weakens a darkroom that C++ implements');
  keeper.remember(weak);
  check(live(keeper.recall()), 'C++ keeps a weak reference Dart passed and returns a copy');
  check(keeper.recognize(retoucher, weak) == 'live', 'A Dart implementation receives and returns a weak reference');

  final backup = PolyGlueWeakRef(other);
  final sighted = keeper.resight(Sighting('door', weak, backup: backup));
  final sightedBackup = sighted.backup;
  check(sighted.name == 'door!' && keptBy(sighted.target) == 1 && sightedBackup != null && keptBy(sightedBackup) == 2, 'A weak reference crosses inside a record and an optional');
  check(keeper.resight(Sighting('gate', weak)).backup == null, 'An absent optional weak reference crosses as null');
  final relayed = keeper.relaySighting(retoucher, Sighting('hall', weak, backup: backup));
  final relayedBackup = relayed.backup;
  check(relayed.name == 'hall redirected' && keptBy(relayed.target) == 2 && relayedBackup != null && keptBy(relayedBackup) == 1, 'A Dart implementation receives and returns weak references inside values');

  // A list, a map and a result of weak references cross into C++ and into the Dart retoucher, and every copy stays weak.
  final roster = keeper.roster(retoucher, [weak, backup], {'attic': weak, 'barn': backup, 'oak': backup});
  check(roster.map(keptBy).join(' ') == '1 2 1 1 2', 'Lists, maps and results of weak references cross both ways');
  final occupant = keeper.occupant({'attic': weak}, 'attic');
  check(occupant.isSuccess && keptBy(occupant.value) == 1, 'A result holds a weak reference');
  check(keeper.occupant({'attic': weak}, 'cellar') == Result<PolyGlueWeakRef<Darkroom>, String>.failure('cellar is empty'), 'A result fails without a weak reference');
  // A record carries weak references in a list, a map and a result, into C++ and into the Dart retoucher.
  final crowd = Crowd([weak, backup], {'attic': weak}, Result.success(backup));
  final crowds = [keeper.regroup(crowd), keeper.relayCrowd(retoucher, crowd)];
  check(crowds.every((regrouped) => regrouped.members.map(keptBy).join(' ') == '2 1' && keptBy(regrouped.rooms['attic']!) == 1 && regrouped.lead.isSuccess && keptBy(regrouped.lead.value) == 2), 'A record holds weak references in a list, a map and a result');
  // Weak references cross async operations directly and inside records, into C++ and into the async operation of the Dart retoucher.
  final noticedLater = await keeper.noticeLater(weak);
  final later = [await keeper.regroupLater(weak, crowd), await keeper.relayLater(retoucher, weak, crowd)];
  // Weak references cross streams directly and inside records, from C++ and from the streams of the Dart retoucher through C++.
  final streamed = [...await keeper.members(crowd).toList(), ...await keeper.relayMembers(retoucher, crowd).toList()];
  final streamedCrowds = [...await keeper.crowds(crowd).toList(), ...await keeper.relayCrowds(retoucher, crowd).toList()];
  check(streamed.map(keptBy).join(' ') == '1 2 1 2' && streamedCrowds.map((item) => item.members.map(keptBy).join(',')).join(' ') == '1,2 1,2 2,1', 'Weak references cross streams both ways');
  check(keptBy(noticedLater) == 1 && later.every((regrouped) => regrouped.members.map(keptBy).join(' ') == '2 1' && keptBy(regrouped.rooms['attic']!) == 1 && regrouped.lead.isSuccess && keptBy(regrouped.lead.value) == 1), 'Weak references cross async operations both ways');

  PolyGlue.release(other);
  check(keeper.roster(retoucher, [weak, backup], {}).map(keptBy).join(' ') == '1 1', 'A released darkroom drops out of the roster');
  PolyGlue.release(room);
  check(!roster.any(live) && !live(occupant.value), 'Weak references in lists and results lock to null once the last owner is released');
  final grouped = [...crowds, ...later, ...streamedCrowds].expand((regrouped) => regrouped.members.followedBy(regrouped.rooms.values));
  final held = [noticedLater, ...streamed, ...grouped];
  check(!held.any(live), 'Weak references a record holds lock to null once the last owner is released');
  check(!live(weak) && !live(keeper.recall()) && !live(sighted.target) && !live(relayed.target), 'Every weak copy locks to null once the last owner is released');
  final noticed = retoucher.noticed;
  check(noticed != null && !live(noticed) && keeper.recognize(retoucher, weak) == 'gone', 'A weak reference a Dart implementation kept locks to null too');
}

// Keeps the shared photo C++ passed after the operation ends, and answers with a new photo one brighter.
final class DartLab implements Lab {
  PolyGlueData? developed;
  List<PolyGlueData> mountedPhotos = [];
  PolyGlueData? freshPrint;

  @override
  Future<PolyGlueData> develop(PolyGlueData photo) async {
    developed = photo;
    await Future<void>.delayed(Duration.zero);
    return PolyGlueData.copyOf(Uint8List.fromList([for (final byte in photo.toBytes()) byte + 1]));
  }

  // Keeps the shared photos of the proofs C++ passed after the operation ends, and answers with the last proof mounted.
  @override
  Future<Proof?> mount(List<Proof> proofs) async {
    mountedPhotos = [for (final proof in proofs) proof.photo];
    await Future<void>.delayed(Duration.zero);
    if (proofs.isEmpty) {
      return null;
    }

    final fresh = PolyGlueData.copyOf(proofs.last.photo.toBytes());
    freshPrint = fresh;
    return Proof(fresh, '${proofs.last.caption} mounted');
  }

  @override
  Future<int> weigh(int frames, Weigh weigh) async {
    await Future<void>.delayed(Duration.zero);
    var total = 0;

    for (var frame = 1; frame <= frames; ++frame) {
      total += weigh(frame);
    }

    return total;
  }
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

    final retoucher = DartRetoucher();
    check(Darkroom.retouch(retoucher) == '6:111213:78', 'A Dart implementation reads and writes lent views and hands C++ a DataRef');
    final pinned = retoucher.pinned;
    check(pinned != null && same(pinned.toBytes(), [11, 12, 13]), 'A Dart implementation keeps a DataRef after its call');
    check(await Darkroom.expose('portra', 8) == 'portra exposed for 8 seconds', 'Dart awaits a static async C++ operation');
    try {
      await Darkroom.expose('portra', 0);
      check(false, 'A static async operation fails when the C++ side refuses it');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.invalidArgument && error.details?.message == 'seconds must be positive', 'A failed static async operation keeps its status and message');
    }
    check(Darkroom.frame(retoucher) == 'dawn framed:67|321|6|dawn:5|noon:7', 'A Dart implementation receives and returns a DataRef inside a record, a list, an optional, a result and a map');
    final keptBytes = retoucher.kept.map((data) => data.toBytes()).toList();
    check(keptBytes.length == 5 && same(keptBytes[0], [5, 6]) && same(keptBytes[1], [1]) && same(keptBytes[2], [2]) && same(keptBytes[3], [3]) && same(keptBytes[4], [6]), 'A Dart implementation keeps a DataRef from other values after the call');
    final album = darkroom.albumOf(PolyGlueData.copyOf(Uint8List.fromList([3])));
    check(album.length == 1 && same(album['photo']!.toBytes(), [3]), 'A Dart caller receives a DataRef inside a map');
    final picked = darkroom.pick(PolyGlueData.copyOf(Uint8List.fromList([4])));
    check(picked.isSuccess && same(picked.value.toBytes(), [4]) && darkroom.pick(null) == Result<PolyGlueData, String>.failure('missing'), 'A Dart caller receives a DataRef inside a result');
    final bundled = darkroom.bundle(Proof(PolyGlueData.copyOf(Uint8List.fromList([8])), 'dusk'), PolyGlueData.copyOf(Uint8List.fromList([9])));
    check(bundled.length == 2 && same(bundled[0].toBytes(), [8]) && same(bundled[1].toBytes(), [9]), 'A Dart caller passes and receives a DataRef inside a record, an optional and a list');
    check(darkroom.bundle(Proof(PolyGlueData.copyOf(Uint8List.fromList([8])), 'dusk'), null).length == 1, 'A Dart caller passes an empty optional DataRef');

    try {
      retoucher.views.single.toBytes();
      check(false, 'A view lent to a Dart implementation ends with its call');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.staleHandle, 'A view used after its call reports a stale handle');
    }

    PolyGlueData? negative;
    final tinted = Darkroom.tint((photo, shade) {
      final offset = shade.toBytes()[0];
      photo.write(Uint8List.fromList(photo.toBytes().map((byte) => byte + offset).toList()));
      negative = shade;
      return PolyGlueData.copyOf(Uint8List.fromList([4, 2]));
    });
    check(tinted == '101112:42', 'A Dart function writes a lent view and hands C++ a DataRef');
    check(negative != null && same(negative!.toBytes(), [9]), 'A Dart function keeps a DataRef after its call');

    // The isolate runs the Dart retoucher on its event loop, so the check yields until C++ sees the result.
    final lab = DartLab();
    ServiceRegistry.set(labService, lab);
    darkroom.order();
    var developed = '';

    for (var tries = 0; tries < 1000 && developed.isEmpty; ++tries) {
      await Future<void>.delayed(const Duration(milliseconds: 1));
      developed = darkroom.developed();
    }

    final developedPhoto = lab.developed;
    check(developed == '67' && developedPhoto != null && same(developedPhoto.toBytes(), [5, 6]), 'An async Dart implementation keeps the DataRef it receives and returns a new one');
    final film = await darkroom.develop(PolyGlueData.copyOf(Uint8List.fromList([1, 2, 3])));
    check(same(film.toBytes(), [2, 3]), 'An async C++ operation takes and returns a DataRef');
    final proofs = await darkroom.album(Proof(PolyGlueData.copyOf(Uint8List.fromList([4, 5, 6])), 'noon'));
    check(proofs.length == 2 && proofs[1].caption == 'noon copy' && same(proofs[0].photo.toBytes(), [4, 5, 6]) && same(proofs[1].photo.toBytes(), [5, 6]), 'An async C++ operation takes and returns DataRef values inside records and lists');
    darkroom.orderMount();
    var mounted = '';

    for (var tries = 0; tries < 1000 && mounted.isEmpty; ++tries) {
      await Future<void>.delayed(const Duration(milliseconds: 1));
      mounted = darkroom.mounted();
    }

    check(mounted == 'dusk mounted:89' && lab.mountedPhotos.length == 2 && same(lab.mountedPhotos[1].toBytes(), [8, 9]), 'An async Dart implementation receives DataRef values inside records and lists and returns one inside an optional record');

    // A PolyGlueData is writable only while it is the sole owner of its bytes, so the write proves the bridge released the owner the lab transferred inside its result.
    final freshPrint = lab.freshPrint;
    freshPrint?.write(Uint8List.fromList([1, 2]));
    check(freshPrint != null && same(freshPrint.toBytes(), [1, 2]), 'The bridge keeps no owner of a DataRef an async Dart implementation returns inside a record');

    await verifyWeakReferences(DartRetoucher());
    await verifyWorkerCalls();
    await verifyOwnImplementations();
    // An isolate of its own closes, so this one stays attached and closes on its own below.
    await Isolate.run(ClosedCallers.verify);
    check(Darkroom.create().blank(4).size == 4, 'Closing one isolate leaves the other attached');
    print('Dart buffers passed');
  } finally {
    await PolyGlue.close();
  }
}
