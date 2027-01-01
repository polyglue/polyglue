import 'dart:typed_data';

import 'package:app_bookclub/app_bookclub.dart';
import 'package:app_shelf/app_shelf.dart' as shelf;
import 'package:app_stamps/app_stamps.dart' as stamps;

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

// A Dart reader of the shelf module, which the book club module's C++ desk calls back.
final class DartReader implements shelf.Reader {
  @override
  int read(shelf.Book book) => book.pages + book.title.length;
}

// A Dart critic of the book club module. It inherits the shelf reader, so it is a mixin class that keeps its stars when it crosses as a reader.
final class DartCritic with Critic {
  @override
  int read(shelf.Book book) => book.pages - 3;

  @override
  int stars() => 3;
}

// A Dart crate of the book club module. Every operation but the last one comes from the shelf module, with its containers and its stream.
final class DartCrate with LabeledCrate {
  DartCrate(this.books);

  final List<shelf.Book> books;

  @override
  List<shelf.Book> stock(shelf.Book? first) => first == null ? books : [first];

  @override
  Result<List<shelf.Book>, String> named(Map<String, shelf.Book> books) => books.isEmpty ? Result.failure('empty') : Result.success(books.values.toList());

  @override
  Stream<shelf.Book> deliveries() => Stream.fromIterable(books);

  @override
  String label() => 'fragile';
}

// The book club module passes the records, enums, flags and interfaces of the shelf module, and one native library holds the bridge of every module.
Future<void> main() async {
  try {
    final desk = Desk.create();

    final book = shelf.Book('Dune', 412);
    final extra = shelf.Book('Odes', 90);
    final loan = desk.lend(Loan(book, shelf.Genre.novel, shelf.Mark.signed, [extra]));
    check(loan.book == shelf.Book('Dune', 824) && loan.genre == shelf.Genre.poetry, 'C++ changes the imported record and enum');
    check(loan.marks == (shelf.Mark.signed | shelf.Mark.rare), 'C++ combines the imported flags');
    check(loan.extras.length == 2 && loan.extras.last == shelf.Book('Dune', 824) && loan.spare == extra, 'A list and an optional of the imported record cross both ways');
    check(desk.read(DartReader(), book) == 4160, 'C++ calls a Dart implementation of the imported interface');

    final Label label = desk.label(book);
    check(label == Label('Dune', 412), 'A generic instance has its specialize name');
    final counts = [TallyInt32(3, 1), TallyInt32(4, 2)];
    check(desk.tally(counts) == TallyInt32(7, 3), 'Each generic instance is its own class named from its arguments');
    final shelf.Score counted = desk.visit(shelf.Score(80, 2));
    check(counted == shelf.Score(80, 3), 'A generic instance the shelf module owns crosses through the book club module');
    check(desk.recount(CountLoan(loan, 4)) == CountLoan(loan, 5), 'The book club module creates an instance of the shelf module\'s generic record');
    check(desk.latest(CountListLoan([loan], 2)) == CountOptionalLoan(2, value: loan), 'Instances over a list and an optional of records cross from Dart');
    check(desk.latest(CountListLoan([], 0)) == CountOptionalLoan(0), 'An empty history has no latest loan');
    final relayed = desk.relay(CountDesk(desk, 1));
    check(relayed.visits == 2 && relayed.value.read(DartReader(), book) == 4160, 'An instance over an interface reference carries a C++ desk through Dart');
    final stamped = desk.stamp(CountDataRef(PolyGlueData.copyOf(Uint8List.fromList([1, 2, 3])), 1));
    check(stamped.visits == 2 && stamped.value.toBytes().join(',') == '1,2,3', 'An instance over a DataRef carries Dart bytes through C++');

    // A derived interface of the book club module inherits a shelf interface, and keeps its derived view when it crosses as the shelf base.
    check(desk.starsOf(DartCritic()) == 3 && desk.starsOf(DartReader()) == -1, 'A Dart critic keeps its stars when it crosses as the shelf reader, and a plain reader has none');
    shelf.ServiceRegistry.set(shelf.readerService, DartCritic());
    final stored = shelf.ServiceRegistry.get(shelf.readerService);
    check(desk.starsOf(stored) == 3 && Critic.cast(stored)?.stars() == 3, 'A Dart critic stored in the shelf reader slot keeps its stars');
    shelf.ServiceRegistry.set(shelf.readerService, DartReader());
    check(Critic.cast(shelf.ServiceRegistry.get(shelf.readerService)) == null, 'A plain reader in the slot is no critic');
    shelf.ServiceRegistry.clear(shelf.readerService);
    final lamp = desk.lamp();
    check(lamp.lumens() == 90 && ReadingLamp.cast(lamp)?.warmth() == 220, 'A C++ reading lamp crosses as the shelf lamp and casts back');

    // The operations a derived interface inherits carry the containers and the stream of the shelf module in both directions.
    final crate = desk.keep(DartCrate([book, extra]));
    check(crate.label() == 'fragile' && crate.stock(null).length == 2 && crate.stock(extra).single == extra, 'Inherited operations carry an optional book and a list of the shelf module');
    check(crate.named({'a': book}) == Result<List<shelf.Book>, String>.success([book]) && crate.named({}) == Result<List<shelf.Book>, String>.failure('empty'), 'An inherited operation carries a map and a result of the shelf module');
    final deliveries = await crate.deliveries().toList();
    check(deliveries.length == 2 && deliveries.first == book && deliveries.last == extra, 'An inherited operation returns a stream of the shelf module');

    // The stamps module imports nothing, and its package uses the same support package as the shelf module.
    check(stamps.Stamp('A1', 5) == stamps.Stamp('A1', 5), 'A record of an independent module of the project works next to the others');
  } finally {
    await PolyGlue.close();
  }

  print('Dart linked modules passed');
}
