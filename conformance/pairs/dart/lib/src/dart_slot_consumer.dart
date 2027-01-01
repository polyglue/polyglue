import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_recorder.dart';

/// Reaches the clerk of a partner through its slot from Dart and records each passed case.
final class DartSlotConsumer {
  DartSlotConsumer(this.partner, this.recorder);

  final SlotPartner partner;
  final DartRecorder recorder;

  void verify() {
    ServiceRegistry.clear(clerkService);
    final provider = recorder.provider;
    final clerk = ServiceRegistry.get(clerkService);
    _require(_isEmpty(clerk), 'missing-service');
    partner.setClerk(1);
    _require(_holds(clerk, provider, 1), 'set');
    partner.setClerk(2);
    _require(_holds(clerk, provider, 2), 'replace');
    partner.clearClerk();
    _require(_isEmpty(clerk), 'clear');
  }

  /// Calls the clerk of a host before it detaches, and returns the check that finds the slot empty after that.
  static void Function() meet(DartRecorder recorder) {
    final clerk = ServiceRegistry.get(clerkService);

    if (!_holds(clerk, recorder.provider, 9)) {
      throw StateError('The clerk of ${recorder.provider} is not in the slot');
    }

    return () => recorder.require(_isEmpty(clerk), 'services.slot.host-detach', 'input-output');
  }

  static bool _isEmpty(Clerk clerk) => !ServiceRegistry.contains(clerkService) && DartRecorder.failure(clerk.name) == PolyGlueStatus.missingService;

  static bool _holds(Clerk clerk, String provider, int number) => ServiceRegistry.contains(clerkService) && clerk.name() == '$provider:$number';

  void _require(bool condition, String name) => recorder.require(condition, 'services.slot.$name', 'input-output');
}
