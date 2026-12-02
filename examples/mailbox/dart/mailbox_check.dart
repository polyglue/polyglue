import 'dart:io';

import 'package:mailbox/mailbox.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

final class DartRecipient implements Recipient {
  final List<String> texts = <String>[];

  @override
  void heard(String text) {
    texts.add(text);
  }
}

Future<void> main() async {
  try {
    // Dart reaches the one shared C++ post office and calls it asynchronously with its own recipient.
    final office = PostOffice.shared();
    final recipient = DartRecipient();

    final first = await office.send(recipient, 'Ana');
    final second = await office.send(recipient, 'Bia');

    check(first.number() == 1 && second.number() == 2, 'C++ completes every letter with a new ticket');

    check(recipient.texts.join('|') == 'Ana|Bia', 'C++ calls the Dart recipient during the async operation');

    // Dart calls the static clock of an interface that C++ and Swift implement.
    final clock = Clock.system();

    check(clock.ticks() == 1 && clock.ticks() == 2, 'The C++ clock counts its ticks');
  } finally {
    await PolyGlue.close();
  }

  stdout.writeln('Dart mailbox passed');
}
