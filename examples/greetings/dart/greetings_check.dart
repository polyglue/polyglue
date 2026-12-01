import 'dart:ffi';
import 'dart:io';

import 'package:polyglue_generated_greetings/polyglue_generated_greetings.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

final class DartGreetingListener implements GreetingListener {
  String text = '';

  @override
  void onGreeting(Greeting greeting) {
    text = greeting.text;
  }
}

// The relay greets with the C++ greeter it receives and hands the same greeter back.
final class DartGreeterRelay implements GreeterRelay {
  @override
  Greeter forward(Greeter greeter, String name) {
    greeter.greet(name);
    return greeter;
  }
}

// A failure whose text is the safe message the C++ caller receives.
final class DartRefusal implements Exception {
  @override
  String toString() => 'The listener refused';
}

// The listener refuses every greeting, so its failure crosses into C++ and back to the Dart caller.
final class DartRefusingListener implements GreetingListener {
  @override
  void onGreeting(Greeting greeting) {
    throw DartRefusal();
  }
}

PolyGlueError failure(void Function() call) {
  try {
    call();
  } on PolyGlueError catch (error) {
    return error;
  }

  throw StateError('The call must fail');
}

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final bindings = NativeBindings.attach(library);

  try {
    // Dart calls the C++ factory on the type itself and passes its own listener as an ordinary argument.
    final greeter = Greeter.create('Hello');

    try {
      check(greeter.greet('Ana').text == 'Hello, Ana', 'C++ greets through the factory result');

      final listener = DartGreetingListener();
      check(greeter.announce(listener, 'Bia') == 2, 'C++ counts both greetings');
      check(listener.text == 'Hello, Bia', 'C++ calls the Dart listener back');

      final relayed = greeter.relay(DartGreeterRelay(), 'Caio');
      check(relayed.text == 'Relayed, Caio' && relayed.count == 2, 'C++ keeps calling the greeter the Dart relay returned');

      // A record carries a C++ greeter to Dart, and another carries a Dart listener to C++.
      final badge = greeter.badge('Hey');

      try {
        check(badge.title == 'Hey' && badge.greeter.greet('Eva').text == 'Hey, Eva', 'The greeter inside the record reaches C++');
      } finally {
        badge.greeter.close();
      }

      final noted = DartGreetingListener();
      final copy = DartGreetingListener();
      check(greeter.post(Note('Fia', noted), copy) == 3, 'C++ greets through the note');
      check(noted.text == 'Hello, Fia' && copy.text == 'Hello, Fia', 'C++ calls the listener inside the record and the optional copy');

      // A C++ failure reaches Dart with the operation and safe message it published.
      final empty = failure(() => greeter.greet(''));
      check(empty.status == PolyGlueStatus.providerFailed && empty.details?.operation == 'greetings.Greeter.greet' && empty.details?.message == 'A greeting needs a name', 'A C++ failure carries its details to Dart');

      // A Dart listener's failure crosses into C++ and comes back with the listener's operation and message.
      final refused = failure(() => greeter.announce(DartRefusingListener(), 'Gil'));
      check(refused.status == PolyGlueStatus.providerFailed && refused.details?.operation == 'greetings.GreetingListener.onGreeting' && refused.details?.message == 'The listener refused', 'A Dart failure carries its details through C++');
    } finally {
      greeter.close();
    }

    await bindings.drainCallbacks();
  } finally {
    bindings.close();
  }

  stdout.writeln('Dart direct calls passed');
}
