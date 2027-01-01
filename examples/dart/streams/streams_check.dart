import 'dart:async';
import 'dart:typed_data';

import 'package:kennel/kennel.dart';

import 'dart_pacer.dart';
import 'dart_walker.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

// Waits until the C++ producers observed the cancellation, because they stop on their own threads.
Future<void> settle(bool Function() done) async {
  for (var attempt = 0; attempt < 200 && !done(); ++attempt) {
    await Future<void>.delayed(const Duration(milliseconds: 10));
  }

  check(done(), 'The producer did not stop');
}

// Starts a stream and drops it without a listener, so only the collector can release its source.
@pragma('vm:never-inline')
void dropWalks(Kennel kennel) {
  kennel.walks(100000);
}

// Allocates until the collector drops the stream and its native finalizer releases the source, which stops the C++ producer.
Future<void> collectWalks() async {
  var garbage = <Object>[];
  final limit = Stopwatch()..start();

  while (Kennel.walking() != 0 && limit.elapsed < const Duration(seconds: 30)) {
    garbage = List<Object>.generate(1 << 16, (index) => 'garbage $index');
    await Future<void>.delayed(Duration.zero);
  }

  check(garbage.isNotEmpty && Kennel.walking() == 0, 'Collecting a stream nobody listened to stops its producer');
}

Future<void> main() async {
  try {
    final kennel = Kennel.create();

    // Each walk arrives in order, with its text, list and optional fields.
    final walks = await kennel.walks(5).toList().timeout(const Duration(seconds: 10));
    check(walks.length == 5, 'Every walk arrives');
    check(walks[2].dog == 'dog 2' && walks[2].minutes == 20 && walks[2].tags.length == 2 && walks[2].tags[1] == 'xx' && walks[2].rating == 2, 'A walk keeps its fields');
    check(walks[3].rating == null, 'A missing rating stays missing');

    final names = await kennel.names().toList().timeout(const Duration(seconds: 10));
    check(names.length == 3 && names[0] == 'Rex' && names[1].isEmpty && names[2] == 'Été', 'Text items keep their UTF-8');

    // A listener that stops early cancels the stream, and the C++ producer stops.
    final first = await kennel.walks(100000).take(2).toList().timeout(const Duration(seconds: 10));
    check(first.length == 2 && first[1].dog == 'dog 1', 'The first walks arrive');
    await settle(() => Kennel.walking() == 0);

    dropWalks(kennel);
    check(Kennel.walking() == 1, 'A stream nobody listened to has a producer');
    await collectWalks();

    // A paused listener stops requesting, and resuming continues where it stopped.
    final received = <int>[];
    var paused = false;
    final done = Completer<void>();
    late final StreamSubscription<Walk> subscription;
    subscription = kennel.walks(4).listen((walk) {
      check(!paused, 'A paused listener receives nothing');
      received.add(walk.minutes);

      if (received.length == 1) {
        paused = true;
        subscription.pause(Future<void>.delayed(const Duration(milliseconds: 50), () => paused = false));
      }
    }, onDone: done.complete);
    await done.future.timeout(const Duration(seconds: 10));
    check(received.length == 4 && received[3] == 30, 'Resuming continues the walks');

    // A failed end reaches the listener as an error with its status.
    try {
      await kennel.closures().toList().timeout(const Duration(seconds: 10));
      throw StateError('Expected the closures stream to fail');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.providerFailed && error.details?.message == 'The kennel is closed', 'The failed end reaches the listener with its producer\'s message');
    }

    // A stream can be listened to only once.
    final once = kennel.names();
    await once.drain<void>();
    try {
      once.listen(null);
      throw StateError('Expected a second listen to fail');
    } on StateError catch (error) {
      check(error.message.contains('already been listened'), 'A second listen fails');
    }

    // References and shared buffers stay valid after their items were read.
    final tags = await kennel.tags(2).toList().timeout(const Duration(seconds: 10));
    check(tags.length == 2 && tags[0].name() == 'tag 0' && tags[1].name() == 'tag 1', 'A stream of interface references keeps each C++ object');
    final photos = await kennel.photos(3).toList().timeout(const Duration(seconds: 10));
    check(photos.length == 3 && photos[2].size == 3 && photos[2].toBytes()[0] == 2, 'A stream of DataRef items shares each buffer');
    final frames = await kennel.frames(2).toList().timeout(const Duration(seconds: 10));
    check(frames.length == 2 && frames[1].label == 'print 1' && frames[1].photo.toBytes()[0] == 1, 'Dart reads DataRef values inside the stream items of a C++ stream');

    PolyGlue.release(kennel);

    // C++ reads the streams a Dart walker returns on its own threads, while this isolate produces the items.
    final trainer = Trainer.create();
    final walker = DartWalker(tags);
    check(await trainer.follow(walker).timeout(const Duration(seconds: 10)) == BigInt.from(1234), 'C++ reads the items of a Dart stream in order');
    check(await trainer.route(walker).timeout(const Duration(seconds: 10)) == 'rex:10+park+lake,bo:5', 'C++ reads records with text and lists from a Dart stream');
    check(await trainer.failure(walker).timeout(const Duration(seconds: 10)) == PolyGlueStatus.invalidState.code, 'A Dart stream that fails ends with the status of its error');
    final refusal = await trainer.refusal(walker).timeout(const Duration(seconds: 10));
    check(refusal.contains('-2147483648..2147483647'), 'An item Dart cannot pass on ends the stream with the reason, not $refusal');
    await settle(() => walker.oversizedStopped);
    check(await trainer.stopEarly(walker).timeout(const Duration(seconds: 10)) == BigInt.from(6), 'C++ reads the first items of an endless Dart stream');
    final drills = await (await trainer.drills(3)).toList().timeout(const Duration(seconds: 10));
    check(drills.join(',') == '1,2,3', 'Dart listens to a stream an async operation returns');
    final badges = await (await trainer.badges(2)).toList().timeout(const Duration(seconds: 10));
    check(badges.length == 2 && badges[1].name() == 'badge 1', 'An async operation returns a stream of interface references that Dart keeps');
    check(await trainer.tagged(walker).timeout(const Duration(seconds: 10)) == 'tag 0,tag 1', 'C++ reads references to its own tags from a Dart stream');
    check(await trainer.photographed(walker).timeout(const Duration(seconds: 10)) == BigInt.from(2730), 'C++ reads the buffers a Dart stream shares');
    check(await trainer.framed(walker).timeout(const Duration(seconds: 10)) == '[frame 0:12][frame 1:345]', 'C++ reads DataRef values inside the stream items of a Dart stream');

    // A PolyGlueData is writable only while it is the sole owner of its bytes, so the writes prove the stream released every owner it held for its items.
    for (final photo in walker.streamedPhotos) {
      photo.write(Uint8List.fromList([7, 7]));
    }

    check(walker.streamedPhotos.length == 2 && walker.streamedPhotos.every((photo) => photo.toBytes()[0] == 7), 'The bridge keeps no owner of a DataRef a Dart stream sends inside a record');
    ServiceRegistry.set(pacerService, DartPacer());
    check(await trainer.paced().timeout(const Duration(seconds: 10)) == BigInt.from(1234), 'C++ reads a stream a Dart async operation returns');
    await settle(() => walker.endlessStopped);
    PolyGlue.release(trainer);

    print('Dart streams passed');
  } finally {
    await PolyGlue.close();
  }
}
