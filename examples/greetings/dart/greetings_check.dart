import 'dart:ffi';
import 'dart:io';

import 'package:polyglue_generated_greetings/polyglue.dart';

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
    } finally {
      greeter.close();
    }

    await bindings.drainCallbacks();
  } finally {
    bindings.close();
  }

  stdout.writeln('Dart direct calls passed');
}
