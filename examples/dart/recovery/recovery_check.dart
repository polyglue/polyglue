import 'dart:async';
import 'dart:typed_data';

import 'package:harbor/harbor.dart';
import 'package:harbor_app/implementations.dart';

import 'dart_crew.dart';
import 'dart_pilot.dart';
import 'ending_isolates.dart';
import 'unprintable_failure.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

Future<void> settle(bool Function() done, String message) async {
  final limit = Stopwatch()..start();

  while (!done()) {
    check(limit.elapsed < const Duration(seconds: 20), message);
    await Future<void>.delayed(const Duration(milliseconds: 5));
  }
}

// Waits for the next outcome a native thread recorded.
Future<String> outcome() async {
  var next = '';
  await settle(() => (next = Harbor.outcome()).isNotEmpty, 'A native caller never got an answer');
  return next;
}

Future<void> expectRefusal(Future<Object?> Function() read) async {
  try {
    await read();
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.conversionFailed, 'The adapter refuses the weight, not $error');
    return;
  }

  throw StateError('The adapter must refuse the weight');
}

// Allocates until the collector dropped the references Dart took over. Any boat still afloat then belongs to nobody.
Future<void> collectBoats(String message) async {
  var garbage = <Object>[];
  final limit = Stopwatch()..start();

  while (Boat.afloat() != 0 && limit.elapsed < const Duration(seconds: 30)) {
    garbage = List<Object>.generate(1 << 16, (index) => 'garbage $index');
    await Future<void>.delayed(Duration.zero);
  }

  check(garbage.isNotEmpty && Boat.afloat() == 0, message);
}

// A value that cannot be converted leaves no reference behind, in either direction.
Future<void> checkOwners(Harbor harbor) async {
  await expectRefusal(() async => harbor.cargo());
  await expectRefusal(harbor.cargoLater);
  await expectRefusal(harbor.cargoStream().drain<void>);
  await collectBoats('A result Dart refused keeps the boats it never read');

  check(harbor.berths(DartPilot()).startsWith('invalidDescriptor'), 'A label that is not text fails the call');
  await collectBoats('A result that failed half way keeps its boats');

  final pilot = DartPilot();
  check(harbor.shifts(pilot).startsWith('invalidDescriptor'), 'A label that is not text fails the call');

  // A PolyGlueData is writable only while it is the sole owner of its bytes.
  pilot.photo.write(Uint8List.fromList([9]));
  check(pilot.photo.toBytes()[0] == 9, 'A result that failed half way keeps no owner of its photo');
}

// Every failure reaches its native caller with the operation, the phase and the message.
Future<void> checkFailures(Harbor harbor) async {
  const unprintable = 'The failure has no message, because its toString failed';
  harbor.work(DartCrew(), DartCrew.succeeding);
  check(await outcome() == 'work 7', 'The crew works');
  harbor.work(DartCrew(StateError('The engine is off')), DartCrew.failing);
  check(await outcome() == 'providerFailed harbor.Crew.work provider: Bad state: The engine is off', 'A failed async operation keeps its details');
  harbor.work(DartCrew(UnprintableFailure()), DartCrew.failing);
  check(await outcome() == 'providerFailed harbor.Crew.work provider: $unprintable', 'A failure without a message reaches the caller of an async operation');
  harbor.crash(DartPilot(failure: UnprintableFailure()));
  check(await outcome() == 'providerFailed harbor.Pilot.crash provider: $unprintable', 'A failure without a message reaches a waiting thread');
  harbor.readTides(DartPilot(stream: Stream<int>.error(UnprintableFailure())), -1);
  check((await outcome()).endsWith(unprintable), 'A failure without a message ends the stream');

  // The caller gets the error of the constructor once, and the constructor never runs again.
  check(harbor.captain() == 'invalidState harbor.Captain.rank board: The captain missed the boat', 'A failed creation reports its own error');
  check(harbor.captain().contains('A failed creation is not retried') && StrandedCaptain.boardings == 1, 'A failed creation is not retried');
}

// A Dart stream starts with the first read, stops when its reader leaves and reports a failed start.
Future<void> checkReaders(Harbor harbor) async {
  final read = StreamController<int>()..add(1);
  harbor.readTides(DartPilot(stream: read.stream), 1);
  check(await outcome() == 'tides 1', 'The reader takes one tide');
  await settle(() => !read.hasListener, 'A reader that leaves stops an idle Dart stream');

  var listened = false;
  final dropped = StreamController<int>(onListen: () => listened = true);
  harbor.dropTides(DartPilot(stream: dropped.stream));
  check(await outcome() == 'dropped', 'The reader drops the tides');
  await Future<void>.delayed(const Duration(milliseconds: 100));
  check(!listened, 'A stream nobody reads never starts');

  final taken = StreamController<int>();
  final other = taken.stream.listen(null);
  harbor.readTides(DartPilot(stream: taken.stream), -1);
  check((await outcome()).contains('already been listened'), 'A stream that cannot start fails its reader');
  await other.cancel();
}

// An isolate that closes or ends leaves nobody waiting.
Future<void> checkEnds() async {
  const ended = 'entry: The isolate that runs this Dart implementation has ended';
  const closed = 'PolyGlue closed in Dart while the stream was open';

  await EndingIsolates.run(EndingIsolates.endWhileWorking);
  check(await outcome() == 'closedContext harbor.Crew.work $ended', 'A running operation fails when its isolate ends');
  await EndingIsolates.run(EndingIsolates.endWhileProducing);
  check(await outcome() == 'closedContext  $ended', 'An open stream fails when its isolate ends');
  await EndingIsolates.run(EndingIsolates.endWhileListening);
  await settle(() => Harbor.producing() == 0, 'An ended isolate stops the producers it listened to');

  check(await EndingIsolates.run(EndingIsolates.closeWhileProducing) == false, 'Closing stops the Dart streams native code reads');
  check((await outcome()).endsWith(closed), 'The reader learns that Dart closed');
  check(await EndingIsolates.run(EndingIsolates.closeWhilePaused) == 'closedContext: $closed', 'A paused listener learns that Dart closed');
  check(await EndingIsolates.run(EndingIsolates.closeWhileActive) == 'closedContext: $closed', 'An active listener learns that Dart closed');
  await settle(() => Harbor.producing() == 0, 'Closing stops the producers Dart listened to');
}

// A result keeps its own copy of the values inside it.
void checkSnapshots() {
  final weights = [const Duration(hours: 1)];
  final nested = [weights];
  final names = {'north'};
  final list = Result<List<List<Duration>>, String>.success(nested);
  final set = Result<Set<String>, String>.success(names);
  weights.add(Duration.zero);
  nested.add([]);
  names.add('south');
  check(list.value.length == 1 && list.value[0].length == 1 && set.value.length == 1, 'A result does not follow later changes');
}

Future<void> main() async {
  final harbor = Harbor.create();
  await checkOwners(harbor);
  await checkFailures(harbor);
  await checkReaders(harbor);
  await checkEnds();
  checkSnapshots();

  await PolyGlue.close().timeout(const Duration(seconds: 20));
  print('Dart recovery passed');
}
