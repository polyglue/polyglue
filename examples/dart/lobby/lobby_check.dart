import 'package:lobby/lobby.dart';

import 'dart_porter.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError('$message: ${Lobby.trouble()}');
  }
}

// Native code of the app also runs inside calls that seem to touch only the runtime, and it may call Dart from there before the call returns.
Future<void> main() async {
  final porter = DartPorter();

  try {
    final lobby = Lobby.create(porter);

    // An observer of the slot runs inside the call that changes the slot.
    lobby.attend();
    ServiceRegistry.set<Porter>(DartPorter());
    check(porter.take().join(',') == 'slot changed', 'Setting a service calls Dart');
    ServiceRegistry.notify<Porter>();
    check(porter.take().join(',') == 'slot changed', 'Notifying a service calls Dart');
    ServiceRegistry.clear<Porter>();
    check(porter.take().join(',') == 'slot changed', 'Clearing a service calls Dart');

    // Taking an item makes room for the next one, so the producer runs inside the take.
    final visitors = await lobby.visitors().toList().timeout(const Duration(seconds: 10));
    check(visitors.join(',') == 'Ana,Rui,Eva', 'Dart reads the visitors');
    check(Lobby.trouble().isEmpty && porter.take().every((note) => note == 'visitors resumed'), 'A stream producer calls Dart');

    // A listener that stops early runs the producer inside the cancellation.
    await lobby.visitors().first.timeout(const Duration(seconds: 10));
    check(Lobby.trouble().isEmpty && porter.take().isNotEmpty, 'A stopped stream calls Dart');

    // The last release runs the destructor.
    lobby.release();
    check(porter.take().join(',') == 'lobby closed', 'A destructor calls Dart');

    // Closing clears the slot while a lobby still observes it, and that lobby ends too. The isolate already refuses calls by then.
    Lobby.create(porter).attend();
    ServiceRegistry.set<Porter>(DartPorter());
    porter.take();
  } finally {
    await PolyGlue.close();
  }

  if (porter.take().isNotEmpty) {
    throw StateError('A closed isolate takes no notes');
  }

  print('Dart lobby passed');
}
