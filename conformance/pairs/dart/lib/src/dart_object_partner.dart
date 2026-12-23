import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_counter.dart';
import 'dart_named_counter.dart';
import 'dart_recorder.dart';

/// The partner that Dart implements for interface references and callbacks.
final class DartObjectPartner implements ObjectPartner {
  Step? _keptStep;
  Step? _lateStep;

  @override
  Counter createCounter(String label, int start) => DartCounter(label, start);

  @override
  NamedCounter createNamed(String label, String owner) => DartNamedCounter(label, owner);

  @override
  Counter echoCounter(Counter counter) => counter;

  @override
  Counter echoNamed(NamedCounter counter) => counter;

  @override
  String useCounter(Counter counter, int amount) => '${counter.label()}:${counter.add(amount)}';

  @override
  String useNamed(NamedCounter counter, int amount) => '${counter.label()}:${counter.owner()}:${counter.add(amount)}';

  @override
  int callScoped(Step step) {
    _lateStep = step;
    return step(1) + step(2) + step(3);
  }

  @override
  bool refusesLateStep() => _refuses(_present(_lateStep));

  @override
  void keep(Step step) => _keptStep = step;

  @override
  int callKept(int value) => _present(_keptStep)(value);

  @override
  void forget() => _keptStep = null;

  @override
  bool callOnce(Step step, int value) {
    step(value);
    return _refuses(step);
  }

  @override
  Step createStep(int amount) =>
      (value) => value + amount;

  static Step _present(Step? step) => step ?? (throw StateError('The Dart partner holds no step'));

  static bool _refuses(Step step) => DartRecorder.failure(() => step(1)) != null;
}
