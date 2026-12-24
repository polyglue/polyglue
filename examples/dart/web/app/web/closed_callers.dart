import 'dart:typed_data';

import 'package:journal/journal.dart' hide Object;
import 'package:polyglue_dart_web_example/journal_checks.dart';

/// Closing Dart Web ends every reference Dart still holds and refuses the calls that reach a Dart implementation, while JavaScript and C++ keep working.
Future<void> closeDartAndRefuse() async {
  final journal = Journal.create('Closing');
  final clock = ServiceRegistry.get<Clock>();
  final pace = journal.pacer(2);
  final weak = Journal.weaken(journal);
  final unread = journal.entries();
  final archive = Archive.create();

  for (final title in ['first', 'second']) {
    journal.add(Entry(title, BigInt.one, BigInt.one, 1, Uint8List(0), Tone.plain, Marks.starred));
  }

  check(pace(1) && weak.lock() != null && clock.now() == BigInt.from(5), 'Every reference works while Dart is attached');

  // Dart closes inside the first call, so the second entry must not reach the browser again.
  var browsed = 0;
  bool browse(Entry entry, int index) {
    browsed += 1;
    PolyGlue.close();
    return true;
  }

  check(await _refused(() => journal.browse(browse)) && browsed == 1, 'A call that reaches a Dart function after Dart closed fails before it runs: $browsed');

  final calls = <String, Object? Function()>{
    'A proxy': journal.stamp,
    'A service': clock.now,
    'A callback': () => pace(1),
    'A weak reference': weak.lock,
    'A new weak reference': () => Journal.weaken(journal),
    'An async call': archive.total,
    'An unread stream': () => unread.first,
    'A new service reference': () => ServiceRegistry.get<Clock>(),
  };

  for (final MapEntry(key: what, value: call) in calls.entries) {
    check(await _refused(call), '$what of a closed Dart fails with closedContext');
  }

  weak.release();
  await PolyGlue.close();
}

Future<bool> _refused(Object? Function() call) async {
  try {
    await call();
    return false;
  } on PolyGlueError catch (error) {
    return error.status == PolyGlueStatus.closedContext;
  }
}
