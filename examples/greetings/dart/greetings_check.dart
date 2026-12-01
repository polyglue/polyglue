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
    } finally {
      greeter.close();
    }

    await bindings.drainCallbacks();
  } finally {
    bindings.close();
  }

  stdout.writeln('Dart direct calls passed');
}
