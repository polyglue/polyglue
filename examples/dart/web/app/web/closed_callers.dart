import 'dart:async';
import 'dart:typed_data';

import 'package:journal/journal.dart' hide Object;
import 'package:polyglue_dart_web_example/journal_checks.dart';

/// Closing Dart Web ends every reference Dart still holds and refuses the calls that reach a Dart implementation, while JavaScript and C++ keep working.
Future<void> closeDartAndRefuse() async {
  final journal = Journal.create('Closing');
  final clock = ServiceRegistry.get(clockService);
  final pace = journal.pacer(2);
  final weak = PolyGlueWeakRef(journal);
  final unread = journal.entries();
  final archive = Archive.create();
  final photo = PolyGlueData.copyOf(Uint8List(3));

  // This stream sends one tick and then waits, so only closing can end it.
  final ticked = Completer<void>();
  final ended = Completer<Object?>();
  Object? failure;
  clock.ticks(1).listen((_) => ticked.complete(), onError: (Object error) => failure = error, onDone: () => ended.complete(failure));
  await ticked.future;

  for (final title in ['first', 'second']) {
    journal.add(Entry(title, BigInt.one, BigInt.one, 1, Uint8List(0), Tone.plain, Marks.starred));
  }

  check(pace(1) && weak.lock() != null && clock.now() == BigInt.from(5), 'Every reference works while Dart is attached');

  // Dart closes inside the first call, so the second entry must not reach the browser again.
  var browsed = 0;
  late final Future<void> closing;
  bool browse(Entry entry, int index) {
    browsed += 1;
    closing = PolyGlue.close();
    return true;
  }

  check(await _refused(() => journal.browse(browse), PolyGlueStatus.closedAttachment) && browsed == 1, 'A call that reaches a Dart function after Dart closed fails before it runs: $browsed');

  final reason = await ended.future.timeout(const Duration(seconds: 5), onTimeout: () => 'nothing');
  check(reason is PolyGlueError && reason.status == PolyGlueStatus.closedContext, 'A stream that waits while Dart closes ends with $reason');

  await closing.timeout(const Duration(seconds: 5));

  final calls = <String, Object? Function()>{
    'A proxy': journal.stamp,
    'A service': clock.now,
    'A callback': () => pace(1),
    'A weak reference': weak.lock,
    'A new weak reference': () => PolyGlueWeakRef(journal),
    'An async call': archive.total,
    'An unread stream': () => unread.first,
    'A new service reference': () => ServiceRegistry.get(clockService),
  };

  for (final MapEntry(key: what, value: call) in calls.entries) {
    check(await _refused(call), '$what of a closed Dart fails with closedContext');
  }

  weak.release();
  photo.release();
  await PolyGlue.close();
}

Future<bool> _refused(Object? Function() call, [PolyGlueStatus status = PolyGlueStatus.closedContext]) async {
  try {
    await call();
    return false;
  } on PolyGlueError catch (error) {
    return error.status == status;
  }
}
