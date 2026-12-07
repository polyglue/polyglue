import 'package:refuge/refuge.dart';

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

    // A dog passed as its base keeps its derived view, so C++ casts it down.
    check(refuge.describe(dog) == 'Rex has 4 legs and is woof', 'C++ casts a Dart reference down to a dog');
    check(refuge.describe(turtle) == 'Shelly has 4 legs and is quiet', 'A turtle is not a dog in C++');

    // A Dart volunteer passed as a visitor binds as a volunteer, so C++ casts it down.
    check(refuge.greet(Guest()) == 'hello Ana', 'A plain visitor stays a visitor');
    check(refuge.greet(Helper()) == 'thanks Bia for 12 hours', 'C++ casts a Dart volunteer down from a visitor');

    // A release through the base frees the derived reference, and a later call fails with a stale handle.
    dog.release();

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
