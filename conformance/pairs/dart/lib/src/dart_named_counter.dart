import 'package:conformance_pairs/conformance_pairs.dart';

/// A counter with an owner that Dart implements.
final class DartNamedCounter implements NamedCounter {
  DartNamedCounter(this._label, this._owner);

  final String _label;
  final String _owner;
  int _total = 0;

  @override
  String label() => _label;

  @override
  String owner() => _owner;

  @override
  int add(int amount) => _total += amount;
}
