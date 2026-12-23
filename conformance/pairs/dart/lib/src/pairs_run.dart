import 'dart:io';
import 'dart:isolate';

import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_host.dart';
import 'host_isolate.dart';

/// Runs every ordered pair of the hosts in this process. Dart or Flutter starts the other hosts, because its VM only runs as the main program.
final class PairsRun {
  /// A Dart program, whose main isolate is the Dart host.
  const PairsRun.dart() : _main = _dart, _side = null;

  /// A Flutter app, whose main isolate is the Flutter host. Dart runs in isolates of its own, without the Flutter engine.
  const PairsRun.flutter() : _main = const DartHost('flutter'), _side = _dart;

  static const _dart = DartHost('dart');
  static const _native = ['c', 'cpp'];
  static const _apple = ['objc', 'swift'];
  static const _virtual = ['java', 'kotlin'];
  static const _desktop = ['python', 'csharp'];
  static final _others = [..._native, if (!Platform.isIOS) ..._virtual, if (!Platform.isIOS && !Platform.isAndroid) ..._desktop, if (Platform.isMacOS || Platform.isIOS) ..._apple];
  static final _collected = [..._others.where((host) => host == 'java' || _desktop.contains(host))];

  final DartHost _main;
  final DartHost? _side;

  List<DartHost> get _programs => [?_side, _main];

  /// The hosts of this process.
  List<String> get hosts => [..._others, for (final program in _programs) program.name];

  Future<void> verify() async {
    for (final host in _others) {
      await _expect(host, 'join', host);
    }

    _main.join();
    final side = _side;
    final partners = side == null ? null : await HostIsolate.start(() => _join(side));

    for (final provider in hosts) {
      await _expectAll('verify', provider);

      for (final program in _programs.where((program) => program.name != provider)) {
        // Flutter calls from the isolate of its interface. Dart calls from one of its own, which releases every object of the provider when it ends.
        await _whileCollecting(identical(program, _dart) ? Isolate.run(() => _verify(program, provider)) : program.verify(provider));
      }
    }

    hosts.where((host) => !_native.contains(host)).forEach(Roster.leave);

    if (partners != null) {
      await _whileCollecting(partners.stop());
    }

    for (final provider in hosts) {
      await _verifyDetach(provider);
    }
  }

  static void Function()? _join(DartHost host) {
    host.join();
    return null;
  }

  static void Function()? _attach(DartHost host) {
    host.attach();
    return null;
  }

  static Future<void> _verify(DartHost program, String provider) async {
    await program.verify(provider);
    await PolyGlue.close();
  }

  // Detaches a host while its clerk is in the slot. It runs last, because Java and Kotlin leave the process runtime together.
  Future<void> _verifyDetach(String provider) async {
    final program = _programs.where((program) => program.name == provider).firstOrNull;
    final clerk = program == null ? null : await HostIsolate.start(() => _attach(program));

    if (clerk == null) {
      await _expect(provider, 'attach', provider);
    }

    await _expectAll('meet', provider);
    final meetings = [
      for (final other in _programs)
        if (other.name != provider) await HostIsolate.start(() => other.meet(provider)),
    ];
    await (clerk == null ? _detach(provider) : _whileCollecting(clerk.stop()));

    for (final meeting in meetings) {
      await _whileCollecting(meeting.stop());
    }

    await _expectAll('miss', provider);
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

    // The releases arrive on the event loop, which needs a turn on a platform where no other host has a collector.
    await Future<void>.delayed(const Duration(milliseconds: 10));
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
