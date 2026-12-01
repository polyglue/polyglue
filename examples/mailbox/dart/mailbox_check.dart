import 'dart:ffi';
import 'dart:io';

import 'package:polyglue_generated_mailbox/polyglue_generated_mailbox.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

final class DartListener implements Listener {
  final List<String> texts = <String>[];

  @override
  void heard(String text) {
    texts.add(text);
  }
}

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final bindings = NativeBindings.attach(library);

  try {
    // The static setup sets the C++ post office, and Dart calls it asynchronously with its own listener.
    Setup.install();
    final office = bindings.services.get<PostOffice>();
    final listener = DartListener();

    try {
      final first = await office.send(listener, 'Ana');
      final second = await office.send(listener, 'Bia');

      try {
        check(first.number() == 1 && second.number() == 2, 'C++ completes every letter with a new ticket');
      } finally {
        first.close();
        second.close();
      }

      check(listener.texts.join('|') == 'Ana|Bia', 'C++ calls the Dart listener during the async operation');
    } finally {
      office.close();
    }

    // Dart calls the static clock of an interface that C++ and Swift implement.
    final clock = Clock.system();

    try {
      check(clock.ticks() == 1 && clock.ticks() == 2, 'The C++ clock counts its ticks');
    } finally {
      clock.close();
    }

    await bindings.drainCallbacks();
  } finally {
    bindings.close();
  }

  stdout.writeln('Dart mailbox passed');
}
