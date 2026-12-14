import 'dart:typed_data';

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
}

/// The checks use only the public API, so the same library compiles for native and Web. JavaScript set the clock before Dart starts.
Future<void> verifyJournal() async {
  final above = BigInt.two.pow(62) + BigInt.from(7);
  check(ServiceRegistry.get<Clock>().now() == above, 'Dart reads the JavaScript clock with an exact 64-bit value');

  final journal = Journal.create('Ana');

  check(journal.owner() == 'Ana', 'A static factory reaches the C++ implementation');
  check(journal.last() == null, 'An empty journal has no last entry');

  final data = Uint8List.fromList([1, 2, 254]);
  final entry = Entry('first', BigInt.parse('-9223372036854775808'), BigInt.parse('18446744073709551615'), 0.5, data, Tone.Loud, Marks.Starred, note: 'kept');
  check(journal.add(entry) == 1, 'C++ stores the entry');
  check(journal.last() == entry, 'Every field round-trips exactly, including the 64-bit extremes');
  check(journal.stamp() == BigInt.parse('9223372036854775801'), 'An int64 result stays exact above 2^53');

  final reader = DartReader();
  check(journal.tell(reader, 'told') == 1, 'C++ calls the Dart reader it receives');
  final told = reader.entries.single;
  check(told.title == 'told' && told.count == BigInt.parse('-9223372036854775808') && told.total == BigInt.parse('18446744073709551615'), 'The reader receives exact 64-bit values');
  check(told.ratio == 0 && told.ratio.isNegative && told.note == null && told.marks == (Marks.Starred | Marks.Shared), 'Negative zero, a missing optional and combined flags cross');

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

  ServiceRegistry.set<Clock>(DartClock());
}
