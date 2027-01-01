import 'package:refuge/refuge.dart';

import 'dart_aviary.dart';
import 'dart_feeder.dart';
import 'dart_night_feeder.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

// A visitor Dart implements, which C++ greets by its nickname.
final class Guest implements Visitor {
  @override
  String nickname() => 'Ana';
}

// A volunteer Dart implements, which C++ casts down from the visitor it receives.
final class Helper implements Volunteer {
  @override
  String nickname() => 'Bia';

  @override
  int hours() => 12;

  @override
  String formalNickname(bool formal) => formal ? 'volunteer ${nickname()}' : nickname();
}

Future<void> main() async {
  try {
    final refuge = Refuge.create();

    // A received resident becomes the most derived interface its C++ object offers, so is and as reach it.
    final tag = refuge.admit('Tag', 0);
    check(tag is! Animal && tag.name() == 'Tag', 'A plain resident stays a resident');

    final turtle = refuge.admit('Shelly', 1);
    check(turtle is Animal && turtle is! Dog, 'A turtle is an animal and not a dog');
    check((turtle as Animal).legs() == 4, 'An animal calls its own operation');

    final rex = refuge.admit('Rex', 2);
    check(rex is Dog, 'A dog arrives as a dog');
    final dog = rex as Dog;
    check(dog.name() == 'Rex' && dog.legs() == 4 && dog.bark(2) == 'woof woof', 'A dog reaches every inherited operation');
    check(dog.formalName(true) == 'Sir Rex', 'Dart calls the C++ overload of an inherited operation by its Dart name');

    // A dog passed as its base keeps its derived view, so C++ casts it down.
    check(refuge.describe(dog) == 'Rex has 4 legs and is woof', 'C++ casts a Dart reference down to a dog');
    check(refuge.describe(turtle) == 'Shelly has 4 legs and is quiet', 'A turtle is not a dog in C++');

    // A Dart volunteer passed as a visitor binds as a volunteer, so C++ casts it down.
    check(refuge.greet(Guest()) == 'hello Ana', 'A plain visitor stays a visitor');
    check(refuge.greet(Helper()) == 'thanks volunteer Bia for 12 hours', 'C++ casts a Dart volunteer down from a visitor and calls the overload of its inherited nickname');

    // Interfaces with async operations inherit. A C++ night pump runs the pumping it inherits, and one returned as a pump arrives as a night pump.
    final nightPump = refuge.nightPump();
    check(await nightPump.pump(5) == 10 && await nightPump.glow() == 'on' && nightPump.shift() == 3, 'A C++ night pump runs its own and its inherited async operations');
    final pump = refuge.pump();
    check(pump is NightPump && pump.shift() == 3, 'A C++ night pump returned as a pump arrives as a night pump');
    final picked = await pump.pick([dog, refuge.admit('Ace', 2) as Dog]);
    check(picked?.name() == 'Ace' && await pump.pick([]) == null, 'Dogs cross inside the list and optional of an async operation');

    // A Dart night feeder stored in the feeder slot binds as a night feeder, so C++ casts it down and the feeding it inherits reaches it through the slot.
    ServiceRegistry.set(feederService, DartNightFeeder());
    check(refuge.nightShift() == 2, 'C++ casts the Dart night feeder stored as a feeder');
    check(await ServiceRegistry.get(feederService).feed(4) == 12, 'The feeding a Dart night feeder inherits reaches it through the feeder slot');
    ServiceRegistry.set(feederService, DartFeeder());
    check(refuge.nightShift() == -1 && await ServiceRegistry.get(feederService).feed(4) == 4, 'A plain Dart feeder is not a night feeder');
    check(await nightPump.adoption() == 'Rex', 'C++ awaits a Dart async operation that takes dogs and returns one');
    check(await nightPump.feedWith(DartNightFeeder(), 5) == 15 && await nightPump.feedWith(DartFeeder(), 5) == 5, 'C++ awaits a Dart feeder passed as a reference');
    ServiceRegistry.clear(feederService);

    // A Dart aviary passed or stored as a visitor binds as an aviary.
    check(refuge.isAviary(DartAviary()) && !refuge.isAviary(Guest()), 'C++ casts a Dart aviary down from a visitor');
    ServiceRegistry.set(visitorService, DartAviary());
    check(refuge.isAviary(ServiceRegistry.get(visitorService)), 'A Dart aviary stored as a visitor keeps its aviary view');
    ServiceRegistry.clear(visitorService);

    // A release through the base frees the derived reference, and a later call fails with a stale handle.
    PolyGlue.release(dog);

    try {
      dog.name();
      check(false, 'A released dog fails');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.staleHandle, 'A released dog reports a stale handle');
    }

    print('Dart inheritance checks passed');
  } finally {
    await PolyGlue.close();
  }
}
