/// Compares the content of values: lists, sets and maps by what they hold, every NaN as equal, zero apart from negative zero, and a date by its instant.
abstract final class Equality {
  static bool same(Object? left, Object? right) => switch ((left, right)) {
    (final double left, final double right) => left == right ? left.isNegative == right.isNegative : left.isNaN && right.isNaN,
    (final DateTime left, final DateTime right) => left.isAtSameMomentAs(right),
    (final List<Object?> left, final List<Object?> right) => _sameItems(left, right),
    (final Set<Object?> left, final Set<Object?> right) => left.length == right.length && left.containsAll(right),
    (final Map<Object?, Object?> left, final Map<Object?, Object?> right) => left.length == right.length && left.entries.every((entry) => right.containsKey(entry.key) && same(entry.value, right[entry.key])),
    _ => left == right,
  };

  static int hash(Object? value) => switch (value) {
    double() => value.isNaN ? double.nan.hashCode : value.hashCode,
    DateTime() => value.microsecondsSinceEpoch.hashCode,
    List<Object?>() => Object.hashAll(value.map(hash)),
    Set<Object?>() => Object.hashAllUnordered(value),
    Map<Object?, Object?>() => Object.hashAllUnordered(value.entries.map((entry) => Object.hash(entry.key, hash(entry.value)))),
    _ => value.hashCode,
  };

  static bool _sameItems(List<Object?> left, List<Object?> right) {
    if (left.length != right.length) {
      return false;
    }

    for (var index = 0; index < left.length; ++index) {
      if (!same(left[index], right[index])) {
        return false;
      }
    }

    return true;
  }
}
