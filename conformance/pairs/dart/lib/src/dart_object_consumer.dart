import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_counter.dart';
import 'dart_named_counter.dart';
import 'dart_recorder.dart';

/// Exchanges objects and callbacks with a partner from Dart and records each passed case.
final class DartObjectConsumer {
  DartObjectConsumer(this.partner, String provider) : recorder = DartRecorder(provider);

  final ObjectPartner partner;
  final DartRecorder recorder;

  void verify() {
    _verifyOwnObjects();
    _verifyCreatedObjects();
    _verifyInheritance();
    _verifyCallbacks();
  }

  // The caller implements these counters and the partner uses them.
  void _verifyOwnObjects() {
    final own = DartCounter('till', 5);
    final other = DartCounter('door', 50);
    _requireInput(partner.useCounter(own, 2) == 'till:7', 'both-directions');
    _requireInput(own.total == 7 && other.total == 50, 'identity');
    _requireRoundTrip(partner.echoCounter(own).add(3) == 10 && own.total == 10 && other.total == 50, 'identity');
  }

  // The partner implements these counters and the caller uses them.
  void _verifyCreatedObjects() {
    final first = partner.createCounter('one', 1);
    final second = partner.createCounter('two', 100);
    _requireInput(first.label() == 'one' && second.label() == 'two', 'factory');
    _requireInput(first.add(1) == 2 && second.add(1) == 101 && first.add(1) == 3, 'multiple-objects');
    _requireRoundTrip(partner.echoCounter(first).add(1) == 4 && first.add(1) == 5, 'factory');
    _requireRoundTrip(partner.echoCounter(second).add(1) == 102 && first.add(1) == 6, 'multiple-objects');
    _requireRoundTrip(partner.useCounter(first, 4) == 'one:10' && first.add(1) == 11, 'both-directions');
  }

  // A derived counter returns as its base, and a Dart type test finds the derived interface again.
  void _verifyInheritance() {
    final own = DartNamedCounter('desk', 'Ana');
    _requireInput(partner.useNamed(own, 4) == 'desk:Ana:4' && own.add(1) == 5, 'inheritance');
    final created = partner.createNamed('safe', 'Bia');
    final echoed = partner.echoNamed(created);
    _requireRoundTrip(echoed.add(6) == 6 && created.add(1) == 7 && echoed is NamedCounter && echoed.owner() == 'Bia' && partner.createCounter('one', 1) is! NamedCounter, 'inheritance');
  }

  void _verifyCallbacks() {
    var calls = 0;
    int step(int value) {
      ++calls;
      return value + 10;
    }

    _requireCallback(partner.callScoped(step) == 36 && calls == 3 && partner.refusesLateStep() && calls == 3, 'scoped');
    partner.keep(step);
    final kept = partner.callKept(7) == 17 && calls == 4;
    partner.forget();
    _requireCallback(kept && DartRecorder.failure(() => partner.callKept(7)) != null && calls == 4, 'retained');
    _requireCallback(partner.callOnce(step, 1) && calls == 5, 'one-shot');
    final created = partner.createStep(20);
    _requireCallback(created(2) == 22 && partner.callScoped(created) == 66, 'return-values');
  }

  void _requireInput(bool condition, String name) => recorder.require(condition, 'interfaces.interface.$name', 'input-output');

  void _requireRoundTrip(bool condition, String name) => recorder.require(condition, 'interfaces.interface.$name', 'round-trip');

  void _requireCallback(bool condition, String name) => recorder.require(condition, 'callbacks.callback.$name', 'callback-and-stream');
}
