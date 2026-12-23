import 'dart:async';
import 'dart:isolate';

import 'package:harbor/harbor.dart';

import 'dart_crew.dart';
import 'dart_pilot.dart';

/// The work an isolate leaves open. It then closes PolyGlue, or ends without closing it as a Flutter hot restart ends an isolate.
final class EndingIsolates {
  const EndingIsolates._();

  /// Runs an entry in an isolate of its own and returns what it reported once the isolate has ended.
  static Future<Object?> run(Future<void> Function(SendPort) entry) async {
    final report = ReceivePort();
    final exit = ReceivePort();
    await Isolate.spawn(entry, report.sendPort, onExit: exit.sendPort, onError: exit.sendPort);
    final ended = await exit.first.timeout(const Duration(seconds: 30));

    if (ended != null) {
      throw StateError('The isolate failed: $ended');
    }

    final reported = await report.first;
    exit.close();
    return reported;
  }

  static Future<void> endWhileWorking(SendPort report) async {
    Harbor.create().work(DartCrew(), DartCrew.endless);
    await _end(report);
  }

  static Future<void> endWhileProducing(SendPort report) async {
    final tides = StreamController<int>()..add(1);
    Harbor.create().readTides(DartPilot(stream: tides.stream), -1);
    await _end(report);
  }

  static Future<void> endWhileListening(SendPort report) async {
    final subscription = Harbor.create().waves().listen(null);
    await Future<void>.delayed(const Duration(milliseconds: 100));
    subscription.pause();
    await _end(report);
  }

  static Future<void> closeWhileProducing(SendPort report) async {
    final tides = StreamController<int>()..add(1);
    Harbor.create().readTides(DartPilot(stream: tides.stream), -1);
    await Future<void>.delayed(const Duration(milliseconds: 100));
    await PolyGlue.close();

    // The app does not know that nobody reads its stream any more, so more items must do nothing.
    for (var tide = 0; tide < 20; ++tide) {
      tides.add(tide);
      await Future<void>.delayed(Duration.zero);
    }

    report.send(tides.hasListener);
  }

  static Future<void> closeWhilePaused(SendPort report) => _closeWhileListening(report, pause: true);

  static Future<void> closeWhileActive(SendPort report) => _closeWhileListening(report, pause: false);

  static Future<void> _closeWhileListening(SendPort report, {required bool pause}) async {
    final waves = StreamIterator(Harbor.create().waves());
    await waves.moveNext();

    // Between two reads a StreamIterator pauses its stream, and a pending read keeps it active. Its error may arrive before the close completes.
    final next = pause ? null : (waves.moveNext()..ignore());
    await PolyGlue.close();

    try {
      await next;

      while (await waves.moveNext()) {}

      report.send('The stream ended without an error');
    } on PolyGlueError catch (error) {
      report.send('${error.status.name}: ${error.details?.message}');
    }
  }

  // The open attachment keeps the isolate alive, so it ends at once.
  static Future<Never> _end(SendPort report) async {
    await Future<void>.delayed(const Duration(milliseconds: 100));
    Isolate.exit(report, true);
  }
}
