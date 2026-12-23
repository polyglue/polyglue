import 'package:conformance_pairs/conformance_pairs.dart';

/// A counter that Dart implements.
final class DartCounter implements Counter {
  DartCounter(this._label, this.total);

  final String _label;
  int total;

  @override
  String label() => _label;

  @override
  int add(int amount) => total += amount;
}
