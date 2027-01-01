import 'dart:async';
import 'dart:typed_data';

import 'package:atlas/atlas.dart' show Compass, Marker, Place, Region, markerService;
import 'package:journal/journal.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

/// Keeps the entries C++ hands to Dart.
final class DartReader implements Reader {
  final entries = <Entry>[];

  @override
  void heard(Entry entry) {
    entries.add(entry);
  }
}

/// A Dart clock that JavaScript and C++ reach through the shared service slot.
final class DartClock implements Clock {
  @override
  BigInt now() => BigInt.parse('-9223372036854775807');

  @override
  Future<BigInt> tick(int steps) async {
    if (steps < 0) {
      throw const PolyGlueError(PolyGlueStatus.invalidArgument);
    }

    await Future<void>.delayed(Duration.zero);
    return now() + BigInt.from(steps);
  }

  @override
  int checksum(PolyGlueData photo) => photo.toBytes().fold(0, (sum, pixel) => sum + pixel);

  @override
  int chime(int times, Bell bell) {
    var rings = 0;

    while (rings < times && bell(rings)) {
      rings += 1;
    }

    return rings;
  }

  @override
  Stream<BigInt> ticks(int count) async* {
    if (count < 0) {
      throw const PolyGlueError(PolyGlueStatus.invalidArgument);
    }

    for (var tick = 1; tick <= count; tick += 1) {
      yield BigInt.from(tick);
    }
  }
}

/// Cancels a stream of the JavaScript clock that sends one tick and then waits forever, so the cancel itself must end the step that waits.
Future<void> verifyWaitingStream() async {
  final first = Completer<BigInt>();
  final reading = ServiceRegistry.get(clockService).ticks(1).listen(first.complete);
  check(await first.future == BigInt.one, 'Dart Web reads the first tick of the JavaScript clock');
  await Future<void>.delayed(const Duration(milliseconds: 20));
  await reading.cancel().timeout(const Duration(seconds: 5), onTimeout: () => throw StateError('Cancelling a stream that waits for its next item must finish'));
}

// A Dart marker of the atlas module.
final class DartMarker implements Marker {
  @override
  int height() => 2;
}

// A Dart cairn of the journal module. It inherits the atlas marker, so it is a mixin class that keeps its stones when it crosses as a marker.
final class DartCairn with Cairn {
  @override
  int height() => 3;

  @override
  int stones() => 12;
}

final class DartTorch implements Torch {
  @override
  int glow() => 4;

  @override
  int beam() => 30;
}

final class DartRinger implements Ringer {
  Bell? kept;
  // The peal the last hang call kept, whose C++ bell works after that call.
  Peal? hung;

  // Returns a peal of Dart bells that C++ owns after this call.
  @override
  Peal peal(int limit) => Peal('dart', (ring) => ring < limit, spare: (ring) => ring == 1);

  // Keeps the peal, so its C++ bell works after this call.
  @override
  bool hang(Peal peal) {
    hung = peal;
    return peal.bell(1);
  }

  @override
  bool rehang(int ring) => hung?.bell(ring) ?? false;

  @override
  List<Bell> bells(int count) => [for (var limit = 1; limit <= count; limit++) (ring) => ring < limit];

  @override
  Result<Bell, Tone> attempt(int limit) => limit > 0 ? Result.success((ring) => ring < limit) : Result.failure(Tone.loud);

  // Returns a carillon of a Dart bell that C++ owns after this call.
  @override
  Carillon carillonOf(int limit) => CarillonRung((ring) => ring < limit);

  @override
  bool carillon(Carillon carillon) => carillon is CarillonRung && carillon.value(1);

  @override
  Map<int, Bell> towers(int count) => {for (var limit = 1; limit <= count; limit++) limit: (ring) => ring < limit};

  @override
  int board(Map<String, Bell> bells) => bells.values.where((bell) => bell(1)).length;

  @override
  void keep(Bell bell) => kept = bell;

  // Returns a bell that C++ owns after this call.
  @override
  Bell chime(int limit) =>
      (ring) => ring < limit;

  // Hands the C++ round a Dart bell that answers odd rings.
  @override
  int round(int rings, Round round) => round(rings, (ring) => ring.isOdd);

  // Asks the C++ tower for a bell and rings it on rings one and three.
  @override
  String tower(Tower tower) {
    final bell = tower(3);
    return '${bell(1)},${bell(3)}';
  }

  // Counts the rings the optional C++ bell answers, or answers -1 without one.
  @override
  int listen(int rings, Bell? bell) => bell == null ? -1 : [for (var ring = 1; ring <= rings; ring++) ring].where(bell).length;

  // Asks the C++ function for a shelf and reads its label.
  @override
  String fetch(Fetch fetch) => fetch('pine').label();

  // Rings the kept bell until it answers false.
  @override
  int ring() {
    final kept = this.kept;

    if (kept == null) {
      return -1;
    }

    var rings = 0;

    while (kept(rings)) {
      rings++;
    }

    return rings * 10;
  }
}

final class DartCampHearth implements CampHearth {
  @override
  Future<int> warm(int degrees) async => degrees * 3;

  @override
  Future<String> crackle() async => 'pop';

  @override
  int logs() => 5;
}

// Asks the stamp it receives about two pages.
final class DartClerk implements Clerk {
  @override
  Future<String> approve(Stamp stamp) async => '${await stamp('a', 1)} ${await stamp('b', 2)}';
}

// C++ asks a Dart function that answers later, one page at a time, and Dart asks the functions of C++ the same way.
Future<void> checkAsyncCallbacks() async {
  final archive = Archive.create();
  final asked = <int>[];
  var busy = false;
  final stamped = await archive.stamped('p', 3, (title, page) async {
    check(!busy, 'The archive waits for the answer about one page before it asks about the next');
    busy = true;
    await Future<void>.delayed(const Duration(milliseconds: 1));
    busy = false;
    asked.add(page);
    return page == 2 ? null : '$title$page';
  });
  check(stamped == 'p1-p3' && asked.join() == '123', 'An async callback answers every page in order');
  check(await archive.stamped('p', 3, null) == '', 'An absent async callback is not asked');

  final stamper = archive.stamper('#');
  check(await stamper('x', 7) == '#x7', 'Dart asks an async callback C++ returned');
  check(await archive.stamped('y', 2, stamper) == '#y1#y2', 'A returned async callback crosses back');
  check(await archive.consult(DartClerk(), '!') == '!a1 !b2', 'A Dart implementation asks the async callback it receives');
  check(
    await archive.arranged((shelf, bell) async {
          await Future<void>.delayed(Duration.zero);
          check(bell(1) && !bell(2), 'A callback an async callback receives works until it answers');
          return shelf;
        }) ==
        'oak',
    'An async callback receives and returns a reference',
  );

  PolyGlueError? failure;

  try {
    await archive.stamped('p', 1, (title, page) async => throw const PolyGlueError(PolyGlueStatus.deadlineExceeded));
  } on PolyGlueError catch (error) {
    failure = error;
  }

  check(failure != null && failure.status == PolyGlueStatus.deadlineExceeded, 'The failure of an async callback reaches its caller with its status');
}

// Keeps the weak journal C++ passed to notice, which never keeps that journal alive, and picks and redirects sightings.
final class DartSpotter implements Spotter {
  PolyGlueWeakRef<Journal>? noticed;

  @override
  PolyGlueWeakRef<Journal> notice(PolyGlueWeakRef<Journal> journal) {
    noticed = journal;
    return journal;
  }

  @override
  PolyGlueWeakRef<Journal> pickSighted(Sighting sighting) => sighting.backup ?? sighting.target;

  @override
  Sighting redirect(PolyGlueWeakRef<Journal> journal, Sighting sighting) => Sighting('${sighting.name} redirected', journal, backup: sighting.target);

  @override
  List<PolyGlueWeakRef<Journal>> line(List<PolyGlueWeakRef<Journal>> journals) => journals.reversed.toList();

  @override
  Map<String, PolyGlueWeakRef<Journal>> rooms(Map<String, PolyGlueWeakRef<Journal>> rooms) => {
    for (final room in rooms.entries)
      if ('aeiou'.contains(room.key[0])) room.key: room.value,
  };

  @override
  Result<PolyGlueWeakRef<Journal>, String> first(List<PolyGlueWeakRef<Journal>> journals) => journals.isEmpty ? Result.failure('nobody') : Result.success(journals.first);

  @override
  Crowd regroup(Crowd crowd) => Crowd(crowd.members.reversed.toList(), crowd.rooms, crowd.lead);

  @override
  Stream<PolyGlueWeakRef<Journal>> members(Crowd crowd) => Stream<PolyGlueWeakRef<Journal>>.fromIterable(crowd.members);

  @override
  Stream<Crowd> crowds(Crowd crowd) => Stream<Crowd>.value(Crowd(crowd.members.reversed.toList(), crowd.rooms, crowd.lead));

  @override
  Future<Crowd> regroupLater(PolyGlueWeakRef<Journal> lead, Crowd crowd) async {
    await Future<void>.delayed(Duration.zero);
    return Crowd(crowd.members.reversed.toList(), crowd.rooms, Result.success(lead));
  }
}

// Locks a weak journal and reads its owner, which tells the journals apart, releasing the strong reference at once so the check never keeps the journal alive.
String ownerOf(PolyGlueWeakRef<Journal> weak) {
  final locked = weak.lock();

  if (locked == null) {
    return 'gone';
  }

  final owner = locked.owner();
  PolyGlue.release(locked);
  return owner;
}

// A weak reference never keeps its journal alive. C++ keeps one, a Dart implementation receives and returns one, directly and inside a record and an optional, and every copy locks to null once the last owner is released.
Future<void> verifyWeakReferences() async {
  final room = Journal.create('Ana');
  final keeper = Journal.create('Kit');
  final other = Journal.create('Bo');
  final weak = PolyGlueWeakRef(room);
  check(ownerOf(weak) == 'Ana', 'Dart weakens a journal that C++ implements');
  keeper.remember(weak);
  check(ownerOf(keeper.recall()) == 'Ana', 'C++ keeps a weak reference Dart passed and returns a copy');
  final spotter = DartSpotter();
  check(keeper.recognize(spotter, weak) == 'live', 'A Dart implementation receives and returns a weak reference');

  final backup = PolyGlueWeakRef(other);
  final sighted = keeper.resight(Sighting('door', weak, backup: backup));
  final sightedBackup = sighted.backup;
  check(sighted.name == 'door!' && ownerOf(sighted.target) == 'Ana' && sightedBackup != null && ownerOf(sightedBackup) == 'Bo', 'A weak reference crosses inside a record and an optional');
  check(keeper.resight(Sighting('gate', weak)).backup == null, 'An absent optional weak reference crosses as null');
  final relayed = keeper.relaySighting(spotter, Sighting('hall', weak, backup: backup));
  final relayedBackup = relayed.backup;
  check(relayed.name == 'hall redirected' && ownerOf(relayed.target) == 'Bo' && relayedBackup != null && ownerOf(relayedBackup) == 'Ana', 'A Dart implementation receives and returns weak references inside values');

  // A list, a map and a result of weak references cross into C++ and into the Dart spotter, and every copy stays weak.
  final roster = keeper.roster(spotter, [weak, backup], {'attic': weak, 'barn': backup, 'oak': backup});
  check(roster.map(ownerOf).join(' ') == 'Ana Bo Ana Ana Bo', 'Lists, maps and results of weak references cross both ways');
  final occupant = keeper.occupant({'attic': weak}, 'attic');
  check(occupant.isSuccess && ownerOf(occupant.value) == 'Ana', 'A result holds a weak reference');
  check(keeper.occupant({'attic': weak}, 'cellar') == Result<PolyGlueWeakRef<Journal>, String>.failure('cellar is empty'), 'A result fails without a weak reference');
  // A record carries weak references in a list, a map and a result, into C++ and into the Dart spotter.
  final crowd = Crowd([weak, backup], {'attic': weak}, Result.success(backup));
  final crowds = [keeper.regroup(crowd), keeper.relayCrowd(spotter, crowd)];
  check(crowds.every((regrouped) => regrouped.members.map(ownerOf).join(' ') == 'Bo Ana' && ownerOf(regrouped.rooms['attic']!) == 'Ana' && regrouped.lead.isSuccess && ownerOf(regrouped.lead.value) == 'Bo'), 'A record holds weak references in a list, a map and a result');
  // Weak references cross async operations directly and inside records, into C++ and into the async operation of the Dart spotter.
  final archive = Archive.create();
  final noticedLater = await archive.noticeLater(weak);
  final later = [await archive.regroupLater(weak, crowd), await archive.relayLater(spotter, weak, crowd)];
  // Weak references cross streams directly and inside records, from C++ and from the streams of the Dart spotter through C++.
  final streamed = [...await archive.members(crowd).toList(), ...await archive.relayMembers(spotter, crowd).toList()];
  final streamedCrowds = [...await archive.crowds(crowd).toList(), ...await archive.relayCrowds(spotter, crowd).toList()];
  check(streamed.map(ownerOf).join(' ') == 'Ana Bo Ana Bo' && streamedCrowds.map((item) => item.members.map(ownerOf).join(',')).join(' ') == 'Ana,Bo Ana,Bo Bo,Ana', 'Weak references cross streams both ways');
  check(ownerOf(noticedLater) == 'Ana' && later.every((regrouped) => regrouped.members.map(ownerOf).join(' ') == 'Bo Ana' && ownerOf(regrouped.rooms['attic']!) == 'Ana' && regrouped.lead.isSuccess && ownerOf(regrouped.lead.value) == 'Ana'), 'Weak references cross async operations both ways');

  PolyGlue.release(other);
  check(keeper.roster(spotter, [weak, backup], {}).map(ownerOf).join(' ') == 'Ana Ana', 'A released journal drops out of the roster');
  PolyGlue.release(room);
  check(roster.every((journal) => ownerOf(journal) == 'gone') && ownerOf(occupant.value) == 'gone', 'Weak references in lists and results lock to null once the last owner is released');
  final grouped = [...crowds, ...later, ...streamedCrowds].expand((regrouped) => regrouped.members.followedBy(regrouped.rooms.values));
  final held = [noticedLater, ...streamed, ...grouped];
  check(held.every((journal) => ownerOf(journal) == 'gone'), 'Weak references a record holds lock to null once the last owner is released');
  check(ownerOf(weak) == 'gone' && ownerOf(keeper.recall()) == 'gone' && ownerOf(sighted.target) == 'gone' && ownerOf(relayed.target) == 'gone', 'Every weak copy locks to null once the last owner is released');
  final noticed = spotter.noticed;
  check(noticed != null && ownerOf(noticed) == 'gone' && keeper.recognize(spotter, weak) == 'gone', 'A weak reference a Dart implementation kept locks to null too');
}

/// The checks use only the public API, so the same library compiles and runs on native and Web.
Future<void> verifyJournal() async {
  final journal = Journal.create('Ana');

  check(journal.owner() == 'Ana', 'A static factory reaches the C++ implementation');
  check(journal.last() == null, 'An empty journal has no last entry');

  final data = Uint8List.fromList([1, 2, 254]);
  final entry = Entry('first', BigInt.parse('-9223372036854775808'), BigInt.parse('18446744073709551615'), 0.5, data, Tone.loud, Marks.starred, note: 'kept');
  check(journal.add(entry) == 1, 'C++ stores the entry');
  check(journal.last() == entry, 'Every field round-trips exactly, including the 64-bit extremes');
  final shell = Object('shell', {'sea'}, Uint8List.fromList([1, 2]));
  final leaf = Object('leaf', const {}, Uint8List(0));
  final found = journal.found([shell, leaf]);
  check(found.length == 2 && found[0] == leaf && found[1] == shell, 'A record named like a type of Dart crosses in a list');
  check(journal.stamp() == BigInt.parse('9223372036854775801'), 'An int64 result stays exact above 2^53');

  final reader = DartReader();
  check(journal.tell(reader, 'told') == 1, 'C++ calls the Dart reader it receives');
  journal.keep(reader);
  check(journal.tell(journal.kept(), 'kept') == 1 && reader.entries.length == 2, 'A Dart reader C++ keeps returns to Dart and still reaches the Dart object');
  final told = reader.entries.first;
  check(told.title == 'told' && told.count == BigInt.parse('-9223372036854775808') && told.total == BigInt.parse('18446744073709551615'), 'The reader receives exact 64-bit values');
  check(told.ratio == 0 && told.ratio.isNegative && told.note == null && told.marks == (Marks.starred | Marks.shared), 'Negative zero, a missing optional and combined flags cross');

  // Lists and arrays keep their order, and 64-bit values stay exact.
  final first = Entry('one', BigInt.one, BigInt.one, 1, Uint8List(0), Tone.plain, Marks.starred);
  final second = Entry('two', BigInt.two, BigInt.two, 2, Uint8List.fromList([2]), Tone.loud, Marks.shared);
  final batched = journal.batch([first, second]);
  check(batched.length == 2 && batched[0].title == 'two' && batched[0].data[0] == 2 && batched[1].title == 'one', 'A list of records crosses in both directions');
  final sizes = Int32List.fromList([4, 5, 6]);
  final weights = Float64List.fromList([1.5]);
  final ids = [BigInt.parse('-9223372036854775808')];
  final single = [1];
  final pair = [2, 3];
  final measured = journal.measure(sizes, weights, ids, [true, false], [single, pair], ['a', null]);
  check(measured == '3:6|3|-9223372036854775808|10|12|a|-', 'Scalar arrays, nested lists and optional elements reach C++');
  final tones = [Tone.loud, Tone.plain];
  final indexed = journal.index({'trip'}, {'trip': BigInt.from(4)}, {1: tones});
  check(indexed.length == 2 && indexed['trip']!.containsAll([BigInt.from(4), BigInt.one]) && indexed['loud']!.contains(BigInt.parse('-9223372036854775808')), 'Sets and maps cross both ways');
  final start = DateTime.utc(1969, 12, 31, 23, 59, 59, 999, 500);
  const length = Duration(hours: 1, microseconds: 1);
  check(
    Voucher('spring') ==
        Voucher(
          'spring',
          day: DateTime.utc(2028, 2, 29),
          opens: DateTime.utc(1969, 12, 31, 23, 59, 59, 999, 999),
          lasts: const Duration(minutes: 90),
          stamp: Uint8List.fromList([0, 127, 255]),
          expires: FieldValue(DateTime.utc(9999, 12, 31, 23, 59, 59, 999, 999)),
          grace: const Duration(seconds: -9223372037, microseconds: 145224),
          seal: FieldValue(Uint8List.fromList([1, 2])),
        ),
    'A voucher takes the defaults of its dates, times and bytes',
  );
  const id = 'ffffffff-ffff-ffff-ffff-fffffffffffe';
  final planned = Visit(id, DateTime.utc(2024, 2, 28), start, length, {'museum', 'park'}, [7], rating: 3, photo: Uint8List.fromList([1, 2]));
  final visit = journal.postpone(planned);
  check(visit.day == DateTime.utc(2024, 2, 29) && visit.start == planned.start.add(const Duration(seconds: 1)) && visit.length == length + const Duration(minutes: 1), 'Dates, timestamps and durations cross as the types of Dart');
  check(visit.id == 'ffffffff-ffff-ffff-ffff-ffffffffffff', 'Uuid values cross as canonical text');
  check(visit.tags.length == 2 && visit.stops.length == 2 && visit.stops.last == 2, 'Records carry sets and lists');
  check(visit.rating == 1.5 && visit.photo == null, 'Records carry optional floating-point and bytes fields');
  final booked = journal.book(DateTime.utc(2025, 1, 2), Result.success(BigInt.from(-5)));
  final refused = journal.book(DateTime.utc(2025, 1, 2), Result.failure('loud'));
  check(booked.isSuccess && booked.value.single.day == DateTime.utc(2025, 1, 2) && booked.value.single.start == DateTime.utc(1969, 12, 31, 23, 59, 59, 995), 'Results carry a success value both ways');
  check(!refused.isSuccess && refused.error == Tone.loud, 'Results carry an error both ways');
  check(journal.confirm(true).isSuccess && journal.confirm(false).error == 'not ready', 'Results without a value cross');
  final scored = journal.feel(MoodScore(126));
  final noted = journal.feel(const MoodNote('calm'));
  final trip = journal.feel(MoodTrip(visit));
  check(scored.first == MoodScore(127) && scored.last == const MoodQuiet(), 'Variants with a scalar case cross both ways');
  check(noted.first == const MoodNote('calm') && trip.first is MoodTrip && (trip.first as MoodTrip).value.id == visit.id, 'Variants with text and record cases cross both ways');
  final ticketed = journal.feel(MoodTicket(Result<int, String>.success(9)));
  final unticketed = journal.feel(MoodTicket(Result<int, String>.failure('late')));
  check(ticketed.first == MoodTicket(Result<int, String>.success(9)) && unticketed.first == MoodTicket(Result<int, String>.failure('late')), 'Variants with a result case cross both ways');
  final titles = journal.titles(EntryPage([first, second], 3));
  check(titles.items.join(',') == 'one,two' && titles.left == 2, 'Generic records and specialize aliases cross');
  final spare = Journal.create('bea');
  final swapped = journal.swap(Desk(journal, spare: spare));
  final alone = journal.swap(Desk(spare));
  check(swapped.main.owner() == 'bea' && swapped.spare?.owner() == journal.owner() && alone.main.owner() == 'bea' && alone.spare == null, 'Records carry interface references both ways');
  final plan = journal.stretch(Plan());
  check(plan.days.join(',') == '1,2,3' && plan.budget == BigInt.parse('9007199254740994'), 'Records carry list and 64-bit field defaults');
  check(Clock.zone() == 'UTC', 'An interface Dart implements has static operations C++ answers');
  final browsed = <String>[];
  final seen = journal.browse((entry, index) {
    browsed.add('$index:${entry.title}');
    return false;
  });
  check(seen == 0 && browsed.join(',') == '0:first', 'C++ calls a Dart function with a record and stops when it answers false');
  final counts = <BigInt>[];
  journal.follow(counts.add);
  journal.add(entry);
  check(counts.length == 1 && counts.single == BigInt.two, 'C++ keeps a Dart function and calls it after the call returned');
  check(offeredTones.length == 2 && offeredTones.last == Tone.loud && sections.join(',') == 'inbox,archive', 'Dart Web reads list constants');
  check(pageSizes.first == BigInt.parse('-9223372036854775808') && pageSizes.last == BigInt.parse('9223372036854775807') && signature.join(',') == '80,0,255', 'Dart Web reads exact int64 arrays and bytes constants');
  final place = journal.visit(Place('lisbon', Region.south));
  check(place.name == 'LISBON' && place.region == Region.south, 'A record of the atlas module crosses through the journal module');
  check(journal.compass().heading(place) == 180 && Compass.create().heading(Place('oslo', Region.north)) == 0, 'An interface of the atlas module reaches Dart from both modules');
  final shelf = journal.shelf();
  check(shelf is Bookcase && shelf.label() == 'oak' && shelf.books() == 3, 'A C++ shelf reaches Dart as the bookcase it is');
  check(journal.shine(DartTorch()) == 34, 'C++ calls a Dart torch through its own and its inherited operation');
  final beacon = journal.beacon();
  check(beacon is SignalBeacon && beacon.color() == 'red' && await beacon.shine(5) == 10 && await beacon.blink() == 'on', 'A C++ signal beacon reaches Dart as itself and runs the async operation it inherits');
  check(beacon is SignalBeacon && await beacon.flash(5, (ring) => ring < 3) == 2, 'An async C++ operation takes a Dart callback and uses its answers');
  final ringer = DartRinger();
  check(journal.ringWith(ringer) == 30, 'A Dart implementation rings a retained callback after the call that passed it returned');
  check(ringer.kept?.call(1) == true, 'A retained callback still works after every call returned');
  Shelf? inspected;
  check(
    journal.inspect((Shelf shelf) {
          inspected = shelf;
          return shelf is Bookcase ? shelf.books() : -1;
        }) ==
        3,
    'A Dart function receives a C++ bookcase as the bookcase it is',
  );
  final kept = inspected;
  check(kept != null && kept.label() == 'oak', 'A Dart function keeps the C++ shelf it received after the call');
  check(journal.fetchWith((label) => kept!) == 'oak', 'C++ reads the shelf a Dart function returns');
  check(journal.fetchedBy(ringer) == 'oak', 'A Dart implementation reads the shelf a C++ lambda returns');
  check(journal.chimedBy(ringer) == 'ring,quiet', 'C++ rings the bell a Dart implementation returns after the call');
  check(journal.pealedBy(ringer) == 'peal,hang,bells,attempt', 'C++ and a Dart implementation exchange bells inside records, lists and results');
  check(journal.rungBy(ringer) == 'carillon,rung,towers,1', 'C++ and a Dart implementation exchange bells inside variants and maps');
  check(journal.carillon(CarillonSteady(4)) == 4 && journal.carillon(CarillonSpare(null)) == 0 && journal.carillon(CarillonMany([(ring) => true, (ring) => false])) == 1, 'C++ reads Dart bells in variant cases');
  check(journal.carillon(CarillonRung((ring) => ring < 3)) == 1 && journal.recarillon(2) && !journal.recarillon(3), 'C++ keeps a Dart bell inside a variant after the call');
  final carillonOf = journal.carillonOf(2);
  check(carillonOf is CarillonRung && carillonOf.value(1) && !carillonOf.value(2), 'Dart rings the C++ bell inside a returned variant');
  check(journal.board({'odd': (ring) => ring.isOdd, 'even': (ring) => ring.isEven}) == 1, 'C++ rings a map of Dart bells');
  final towers = journal.towers(2);
  check(towers.length == 2 && towers[1]?.call(1) == false && towers[2]?.call(1) == true, 'Dart rings a returned map of C++ bells');
  check(journal.hang(Peal('dart', (ring) => ring < 3)) == 1 && journal.rehang(2) && !journal.rehang(3), 'C++ keeps a Dart bell inside a peal after the call');
  final peal = journal.peal(2);
  check(peal.bell(1) && !peal.bell(2) && peal.spare?.call(1) == true, 'Dart rings the C++ bells inside a returned peal');
  check(journal.toll([(ring) => true, (ring) => false, (ring) => true]) == 2, 'C++ rings a list of Dart bells');
  final bells = journal.bells(2);
  check(bells.length == 2 && !bells[0](1) && bells[1](1), 'Dart rings a returned list of C++ bells');
  final attempted = journal.attempt(2);
  check(attempted.isSuccess && attempted.value(1) && !journal.attempt(0).isSuccess, 'Dart rings a C++ bell inside a result');
  check(journal.roundedBy(ringer) == '2,true,false', 'A Dart implementation calls C++ callbacks that take and return Dart functions');
  check(journal.round(3, (rings, bell) => [for (var ring = 1; ring <= rings; ring++) ring].where(bell).length) == 2, 'A Dart function receives a C++ bell and rings it');
  check(
    journal.tower(
          (limit) =>
              (ring) => ring < limit,
        ) ==
        'ring,quiet',
    'C++ rings the bell a Dart function returns',
  );
  check(journal.listenedBy(ringer) == '-1,2', 'A Dart implementation takes an absent and a present optional C++ bell');
  check(journal.maybe(3, null) == -1 && journal.maybe(3, (ring) => ring != 2) == 2, 'Dart passes an absent and a present optional bell');
  final pace = journal.pacer(2);
  final suggest = journal.suggester(2);
  check([suggest(), suggest(), suggest()].join(',') == 'idea 1,idea 2,null', 'Dart calls a native function once for each optional answer');
  check(pace(1) && !pace(2), 'Dart rings the bell C++ returns after the call');
  ServiceRegistry.set(hearthService, DartCampHearth());
  check(journal.hearthLogs() == 5 && await ServiceRegistry.get(hearthService).warm(4) == 12, 'A Dart camp hearth stored as a hearth keeps its logs and runs the async operation it inherits');
  ServiceRegistry.clear(hearthService);
  check(journal.stonesOf(DartCairn()) == 12 && journal.stonesOf(DartMarker()) == -1, 'A Dart cairn keeps its stones when it crosses as the atlas marker, and a plain marker has none');
  ServiceRegistry.set(markerService, DartCairn());
  final storedMarker = ServiceRegistry.get(markerService);
  check(journal.stonesOf(storedMarker) == 12 && Cairn.cast(storedMarker)?.stones() == 12, 'A Dart cairn stored in the atlas marker slot keeps its stones');
  ServiceRegistry.set(markerService, DartMarker());
  check(Cairn.cast(ServiceRegistry.get(markerService)) == null, 'A plain marker in the slot is no cairn');
  ServiceRegistry.clear(markerService);
  final lens = journal.lens();
  check(lens.zoom() == 8 && Spyglass.cast(lens)?.reach() == 400, 'A C++ spyglass crosses as the atlas lens and casts back');
  final photo = PolyGlueData.copyOf(Uint8List.fromList([1, 2, 250]));
  check(journal.brighten(photo, 10) == 3 && photo.toBytes().join(',') == '11,12,4', 'C++ writes the shared bytes of a Dart PolyGlueData in place');
  check(journal.coverPhoto() == null, 'A journal has no cover before Dart lends one');
  journal.cover(photo);
  photo.release();
  final cover = journal.coverPhoto();
  check(cover != null && cover.size == 3 && cover.toBytes().join(',') == '11,12,4', 'C++ keeps its own reference after Dart releases its own');
  final streamed = await journal.entries().map((entry) => entry.title).toList();
  final firstStreamed = await journal.entries().first;
  check(streamed.join(',') == 'first,first' && firstStreamed.title == 'first', 'Dart Web reads a C++ stream of records and cancels it after the first item');
  final shelves = await (await Archive.shared().shelves(3)).toList();
  check(shelves.join(',') == '1,2,3', 'Dart Web awaits an async C++ stream');
  try {
    await Archive.shared().shelves(-1);
    check(false, 'An async stream fails when the C++ side refuses it');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.invalidArgument, 'A refused async stream keeps its status');
  }
  try {
    await Archive.shared().broken().toList();
    check(false, 'A C++ stream that fails ends with an error');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.providerFailed && error.details?.message == 'The archive is flooded', 'A failed C++ stream reaches Dart Web with its message');
  }
  final scales = journal.scales();
  check(scales.length == 2 && scales[0] == BigInt.parse('18446744073709551615') && scales[1] == BigInt.zero, 'An unsigned 64-bit array stays exact');

  final total = await Archive.shared().total();
  check(total == BigInt.parse('18446744073709551557'), 'An async uint64 result stays exact');

  // create() opens a new C++ archive each time, and shared() always returns the one shared archive, whose async operations Dart awaits.
  final shared = Archive.shared();
  final opened = Archive.opened();
  check(await Archive.shared().total() == total, 'The shared archive answers an async call');
  check(Archive.opened() == opened, 'shared() returns the archive it already opened');
  final created = Archive.create();
  check(Archive.opened() == opened + 1, 'create() opens a new archive');
  check(await created.total() == total && await shared.total() == total, 'A created archive and the first shared reference both answer');
  check(await Archive.file('trip', 2) == 'trip on shelf 2', 'Dart Web awaits a static async C++ operation');
  try {
    await Archive.file('trip', 0);
    check(false, 'A static async operation fails when the C++ side refuses it');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.invalidArgument && error.details?.message == 'shelf must be positive', 'A failed static async operation keeps its status and message');
  }

  ServiceRegistry.set(clockService, DartClock());
  await verifyWeakReferences();
  await checkAsyncCallbacks();
}
