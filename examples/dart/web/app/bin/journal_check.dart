import 'package:journal/journal.dart';
import 'package:polyglue_dart_web_example/journal_checks.dart';

/// Runs the checks of the page natively, where the conditional exports pick the dart:ffi implementation and the support opens the journal library on the first call.
Future<void> main() async {
  // This journal stays reachable and owns a Dart function, and closing does not wait for the collector to drop it.
  final held = Journal.create('Held')..follow((count) {});

  try {
    await verifyJournal();

    // The collector drops journals whose C++ objects keep Dart functions. Releasing them reaches Dart, which a finalizer must never do, so the support releases them after the finalizer returns.
    for (var round = 0; round < 2000; round++) {
      Journal.create('Guest $round').follow((count) {});
      check(List<List<int>>.generate(200, (row) => List<int>.filled(200, row)).length == 200, 'Allocates until the collector runs');
    }

    await Future<void>.delayed(const Duration(milliseconds: 200));
    check(ServiceRegistry.get(clockService).now() == BigInt.parse('-9223372036854775807'), 'Dart reads back the clock it set through the native slot');
  } finally {
    await PolyGlue.close().timeout(const Duration(seconds: 60));
  }

  check(_closed(held), 'A reference that outlives the isolate attachment reports closedContext');
  print('Dart native journal passed');
}

bool _closed(Journal journal) {
  try {
    journal.follow((count) {});
    return false;
  } on PolyGlueError catch (error) {
    return error.status == PolyGlueStatus.closedContext;
  }
}
