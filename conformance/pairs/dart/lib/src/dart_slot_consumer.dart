import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_recorder.dart';

/// Reaches the clerk of a partner through its slot from Dart and records each passed case.
final class DartSlotConsumer {
  DartSlotConsumer(this.partner, this.provider) : recorder = DartRecorder(provider);

  final SlotPartner partner;
  final String provider;
  final DartRecorder recorder;
  int _signals = 0;

  Future<void> verify() async {
    ServiceRegistry.clear<Clerk>();
    final clerk = ServiceRegistry.get<Clerk>();
    _require(_isEmpty(clerk), 'missing-service');
    final watching = ServiceRegistry.observe<Clerk>().listen((_) => ++_signals);
    final watched = await _signaled(0);
    partner.setClerk(1);
    final set = await _signaled(1);
    _require(_holds(clerk, provider, 1), 'set');
    partner.notifyClerk();
    final notified = await _signaled(2);
    partner.setClerk(2);
    _require(_holds(clerk, provider, 2), 'replace');
    await watching.cancel();
    final count = _signals;
    partner.clearClerk();
    _require(watched && set && notified && _signals == count, 'observe');
    _require(_isEmpty(clerk), 'clear');
  }

  /// Calls the clerk of a host before it detaches, and returns the check that finds the slot empty after that.
  static void Function() meet(String provider) {
    final clerk = ServiceRegistry.get<Clerk>();

    if (!_holds(clerk, provider, 9)) {
      throw StateError('The clerk of $provider is not in the slot');
    }

    return () => DartRecorder(provider).require(_isEmpty(clerk), 'services.slot.host-detach', 'input-output');
  }

  static bool _isEmpty(Clerk clerk) => !ServiceRegistry.contains<Clerk>() && DartRecorder.failure(clerk.name) == PolyGlueStatus.missingService;

  static bool _holds(Clerk clerk, String provider, int number) => ServiceRegistry.contains<Clerk>() && clerk.name() == '$provider:$number';

  // The first signal comes when the observation starts, and each later one after a change.
  Future<bool> _signaled(int count) => DartRecorder.becomes(() => _signals > count);

  void _require(bool condition, String name) => recorder.require(condition, 'services.slot.$name', 'input-output');
}
