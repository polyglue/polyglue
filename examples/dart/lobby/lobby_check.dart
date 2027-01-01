import 'package:lobby/lobby.dart';

import 'dart_doorman.dart';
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

    // The doorman leaves inside the call that takes the last reference to him.
    lobby.post();
    check(ServiceRegistry.get(doormanService).greet('Ana') == 'Welcome, Ana', 'Dart reaches the C++ doorman');
    ServiceRegistry.set(doormanService, DartDoorman());
    check(porter.take().join(',') == 'doorman left', 'Replacing a service calls Dart');
    lobby.post();
    ServiceRegistry.clear(doormanService);
    check(porter.take().join(',') == 'doorman left', 'Clearing a service calls Dart');

    // Taking an item makes room for the next one, so the producer runs inside the take.
    final visitors = await lobby.visitors().toList().timeout(const Duration(seconds: 10));
    check(visitors.join(',') == 'Ana,Rui,Eva', 'Dart reads the visitors');
    check(Lobby.trouble().isEmpty && porter.take().every((note) => note == 'visitors resumed'), 'A stream producer calls Dart');

    // A listener that stops early runs the producer inside the cancellation.
    await lobby.visitors().first.timeout(const Duration(seconds: 10));
    check(Lobby.trouble().isEmpty && porter.take().isNotEmpty, 'A stopped stream calls Dart');

    // The last release runs the destructor.
    PolyGlue.release(lobby);
    check(porter.take().join(',') == 'lobby closed', 'A destructor calls Dart');

    // Closing releases a lobby that Dart still holds.
    Lobby.create(porter);
  } finally {
    await PolyGlue.close();
  }

  if (porter.take().isNotEmpty) {
    throw StateError('A closed isolate takes no notes');
  }

  print('Dart lobby passed');
}
