import 'dart:io';
import 'dart:isolate';

import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_clerk_isolate.dart';
import 'dart_host.dart';

/// Runs every ordered pair of the hosts in this process. Dart starts the other hosts, because its VM only runs as the main program.
abstract final class PairsRun {
  static const _dart = DartHost('dart');
  static const _native = ['c', 'cpp'];
  static const _apple = ['objc', 'swift'];
  static final _others = [..._native, 'java', 'kotlin', 'python', 'csharp', if (Platform.isMacOS) ..._apple];
  static const _collected = ['java', 'python', 'csharp'];
  static final hosts = [..._others, 'dart'];

  static Future<void> verify() async {
    for (final host in _others) {
      await _expect(host, 'join', host);
    }

    _dart.join();

    for (final provider in hosts) {
      await _expectAll('verify', provider);

      if (provider != 'dart') {
        await _whileCollecting(Isolate.run(() => _verify(provider)));
      }
    }

    await _verifyDetach();
  }

  // The isolate of its own releases every object of the provider when it ends.
  static Future<void> _verify(String provider) async {
    await _dart.verify(provider);
    await PolyGlue.close();
  }

  // Detaches every host in turn while its clerk is in the slot. It runs last, because Java and Kotlin leave the process runtime together.
  static Future<void> _verifyDetach() async {
    hosts.where((host) => !_native.contains(host)).forEach(Roster.leave);

    for (final provider in hosts) {
      if (provider == 'dart') {
        final clerk = await DartClerkIsolate.start(_dart);
        await _expectAll('meet', provider);
        await _whileCollecting(clerk.stop());
      } else {
        await _expect(provider, 'attach', provider);
        await _expectAll('meet', provider);
        final miss = _dart.meet(provider);
        await _detach(provider);
        miss();
      }

      await _expectAll('miss', provider);
    }
  }

  // An isolate that closes waits for the references of the other hosts, and an idle process never runs their collectors.
  static Future<void> _whileCollecting(Future<void> work) async {
    var ended = false;

    Future<void> collectUntilEnded() async {
      while (!ended) {
        await _collect();
      }
    }

    await Future.wait([work.whenComplete(() => ended = true), collectUntilEnded()]);
  }

  // Dart has no call that runs its collector, so enough garbage makes it release the references of the isolates that ended.
  static Future<void> _collect() async {
    List.generate(40, (_) => List.filled(1 << 18, 0));

    for (final host in _collected) {
      await _expect(host, 'collect', host);
    }
  }

  // A host leaves the process runtime once the collectors released the references to its objects.
  static Future<void> _detach(String host) async {
    for (var attempt = 0; attempt < 100; ++attempt) {
      await _collect();

      if (await Roster.run(host, 'detach', host)) {
        return;
      }
    }

    throw StateError('Another host still holds an object of $host');
  }

  static Future<void> _expectAll(String action, String provider) async {
    for (final host in _others.where((host) => host != provider)) {
      await _expect(host, action, provider);
    }
  }

  static Future<void> _expect(String host, String action, String other) async {
    if (!await Roster.run(host, action, other)) {
      throw StateError('$host did not finish $action with $other');
    }
  }
}
